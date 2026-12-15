// Multips2 Lobby: servidor mínimo de "presentación" para el netplay por internet.
// Solo intercambia las direcciones de los dos PCs (descripciones ICE). La partida va directa
// entre los PCs, o por el relé TURN de Cloudflare si el NAT no deja conexión directa.
//
// Rutas (todas devuelven JSON; HTTPDownloader de PCSX2 solo hace GET y POST sin cabeceras propias):
//   POST /v1/rooms                       {v, info}                -> 201 {code, token, ttl_ms}
//   POST /v1/rooms/:code/join            {v, info}                -> 200 {token, host_info}
//   POST /v1/rooms/:code/ice-servers     {token}                  -> 200 {stun:[...], turn:[...]}
//   POST /v1/rooms/:code/description     {token, description}     -> 200
//   GET  /v1/rooms/:code/peer?token=...                           -> 200 {info, description} | 204
//   POST /v1/rooms/:code/close           {token}                  -> 200
import { DurableObject } from "cloudflare:workers";
import { generateRoomCode, normalizeRoomCode } from "./room-code.js";
import { Room } from "./room.js";
import { parseTurnServers } from "./ice.js";

const STUN_SERVERS = [
	{ host: "stun.cloudflare.com", port: 3478 },
	{ host: "stun.l.google.com", port: 19302 },
];
const TURN_TTL_SEC = 6 * 60 * 60;

function json(status, body) {
	if (status === 204)
		return new Response(null, { status });
	return new Response(JSON.stringify(body), {
		status,
		headers: { "content-type": "application/json; charset=utf-8", "cache-control": "no-store" },
	});
}

async function readJson(request) {
	// PCSX2 envía el cuerpo como application/x-www-form-urlencoded, pero el contenido es JSON.
	const text = await request.text();
	if (text.length > 16 * 1024)
		return null;
	try {
		return JSON.parse(text);
	} catch {
		return null;
	}
}

async function iceServers(env) {
	let turn = [];
	if (env.TURN_KEY_ID && env.TURN_KEY_API_TOKEN) {
		const r = await fetch(`https://rtc.live.cloudflare.com/v1/turn/keys/${env.TURN_KEY_ID}/credentials/generate-ice-servers`, {
			method: "POST",
			headers: { Authorization: `Bearer ${env.TURN_KEY_API_TOKEN}`, "Content-Type": "application/json" },
			body: JSON.stringify({ ttl: TURN_TTL_SEC }),
		});
		if (r.ok)
			turn = parseTurnServers((await r.json()).iceServers);
	}
	return { stun: STUN_SERVERS, turn };
}

export class LobbyRoom extends DurableObject {
	constructor(ctx, env) {
		super(ctx, env);
		this.room = new Room(ctx.storage);
	}

	async fetch(request) {
		const url = new URL(request.url);
		const action = url.pathname.slice(1);
		const body = request.method === "POST" ? await readJson(request) : null;
		if (request.method === "POST" && body === null)
			return json(400, { error: "json" });

		let r;
		switch (action) {
			case "create": r = await this.room.create(body); break;
			case "join": r = await this.room.join(body); break;
			case "description": r = await this.room.setDescription(body); break;
			case "peer": r = await this.room.peer(url.searchParams.get("token")); break;
			case "close": r = await this.room.close(body); break;
			case "check": r = (await this.room.isValidToken(body.token)) ? { status: 200, body: {} } : { status: 403, body: { error: "token" } }; break;
			default: return json(404, { error: "route" });
		}

		const expires = await this.room.expiresAt();
		if (expires !== null)
			await this.ctx.storage.setAlarm(expires);
		return json(r.status, r.body);
	}

	async alarm() {
		await this.room.load(); // borra la sala si ya caducó
		const expires = await this.room.expiresAt();
		if (expires !== null)
			await this.ctx.storage.setAlarm(expires);
	}
}

function roomStub(env, code) {
	return env.LOBBY_ROOM.get(env.LOBBY_ROOM.idFromName(code));
}

function forward(stub, action, request, body) {
	const url = new URL(request.url);
	return stub.fetch(`https://room/${action}${url.search}`, {
		method: request.method,
		body: body === undefined ? undefined : JSON.stringify(body),
	});
}

export default {
	async fetch(request, env) {
		const url = new URL(request.url);
		const parts = url.pathname.split("/").filter(Boolean);

		if (parts.length === 0 || (parts.length === 1 && parts[0] === "v1"))
			return json(200, { service: "multips2-lobby", v: 1 });
		if (parts[0] !== "v1" || parts[1] !== "rooms")
			return json(404, { error: "route" });

		// POST /v1/rooms: crear sala con un código libre.
		if (parts.length === 2) {
			if (request.method !== "POST")
				return json(405, { error: "method" });
			const body = await readJson(request);
			if (body === null)
				return json(400, { error: "json" });
			for (let attempt = 0; attempt < 5; attempt++) {
				const code = generateRoomCode();
				const r = await forward(roomStub(env, code), "create", request, body);
				if (r.status === 409)
					continue;
				if (r.status !== 201)
					return r;
				return json(201, { code, ...(await r.json()) });
			}
			return json(503, { error: "busy" });
		}

		const code = normalizeRoomCode(decodeURIComponent(parts[2]));
		if (!code || parts.length !== 4)
			return json(404, { error: "not_found" });
		const action = parts[3];
		const stub = roomStub(env, code);

		if (action === "peer") {
			if (request.method !== "GET")
				return json(405, { error: "method" });
			return forward(stub, "peer", request);
		}
		if (request.method !== "POST")
			return json(405, { error: "method" });
		const body = await readJson(request);
		if (body === null)
			return json(400, { error: "json" });

		if (action === "ice-servers") {
			// Solo quien tiene un token de la sala recibe credenciales TURN (cuestan saldo si se abusa).
			const check = await forward(stub, "check", request, { token: body.token });
			if (check.status !== 200)
				return check;
			return json(200, await iceServers(env));
		}
		if (["join", "description", "close"].includes(action))
			return forward(stub, action, request, body);
		return json(404, { error: "route" });
	},
};
