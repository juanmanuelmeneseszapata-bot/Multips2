// Lógica de una sala, sin depender de Cloudflare (se prueba con Node).
// La sala guarda solo lo necesario para que dos PCs se encuentren y se borra sola.

export const ROOM_TTL_MS = 10 * 60 * 1000; // la sala vive 10 minutos si nadie se une
export const AFTER_JOIN_TTL_MS = 3 * 60 * 1000; // y 3 minutos más tras unirse el invitado
export const MAX_DESCRIPTION_LEN = 4096; // JUICE_MAX_SDP_STRING_LEN
export const MAX_INFO_LEN = 1024;
export const PROTOCOL_VERSION = 1;

function randomToken() {
	const bytes = crypto.getRandomValues(new Uint8Array(16));
	return Array.from(bytes, (b) => b.toString(16).padStart(2, "0")).join("");
}

function result(status, body) {
	return { status, body };
}

function checkInfo(info) {
	if (info === undefined)
		return {};
	if (typeof info !== "object" || info === null || Array.isArray(info))
		return null;
	return JSON.stringify(info).length <= MAX_INFO_LEN ? info : null;
}

export class Room {
	// storage: objeto con get(key) / put(key, value) / deleteAll() (API de Durable Objects).
	constructor(storage, now = () => Date.now(), makeToken = randomToken) {
		this.storage = storage;
		this.now = now;
		this.makeToken = makeToken;
	}

	async load() {
		const room = await this.storage.get("room");
		if (room && room.expires_at <= this.now()) {
			await this.storage.deleteAll();
			return null;
		}
		return room ?? null;
	}

	async save(room) {
		await this.storage.put("room", room);
	}

	roleFor(room, token) {
		if (typeof token !== "string" || token.length === 0)
			return null;
		if (token === room.host.token)
			return "host";
		if (room.guest && token === room.guest.token)
			return "guest";
		return null;
	}

	async create(body) {
		if (body?.v !== PROTOCOL_VERSION)
			return result(400, { error: "version" });
		const info = checkInfo(body.info);
		if (info === null)
			return result(400, { error: "info" });
		if (await this.load())
			return result(409, { error: "exists" });
		const token = this.makeToken();
		await this.save({
			expires_at: this.now() + ROOM_TTL_MS,
			host: { token, info, description: null },
			guest: null,
		});
		return result(201, { token, ttl_ms: ROOM_TTL_MS });
	}

	async join(body) {
		if (body?.v !== PROTOCOL_VERSION)
			return result(400, { error: "version" });
		const info = checkInfo(body.info);
		if (info === null)
			return result(400, { error: "info" });
		const room = await this.load();
		if (!room)
			return result(404, { error: "not_found" });
		if (room.guest)
			return result(409, { error: "full" });
		const token = this.makeToken();
		room.guest = { token, info, description: null };
		room.expires_at = Math.min(room.expires_at, this.now() + AFTER_JOIN_TTL_MS);
		await this.save(room);
		return result(200, { token, host_info: room.host.info });
	}

	async setDescription(body) {
		const room = await this.load();
		if (!room)
			return result(404, { error: "not_found" });
		const role = this.roleFor(room, body?.token);
		if (!role)
			return result(403, { error: "token" });
		const d = body.description;
		if (typeof d !== "string" || d.length === 0 || d.length > MAX_DESCRIPTION_LEN)
			return result(400, { error: "description" });
		room[role].description = d;
		await this.save(room);
		return result(200, { ok: true });
	}

	// Devuelve lo del otro PC. 204 = todavía no está.
	async peer(token) {
		const room = await this.load();
		if (!room)
			return result(404, { error: "not_found" });
		const role = this.roleFor(room, token);
		if (!role)
			return result(403, { error: "token" });
		const other = role === "host" ? room.guest : room.host;
		if (!other || !other.description)
			return result(204, null);
		return result(200, { info: other.info, description: other.description });
	}

	async close(body) {
		const room = await this.load();
		if (!room)
			return result(200, { ok: true });
		if (!this.roleFor(room, body?.token))
			return result(403, { error: "token" });
		await this.storage.deleteAll();
		return result(200, { ok: true });
	}

	async isValidToken(token) {
		const room = await this.load();
		return !!room && this.roleFor(room, token) !== null;
	}

	async expiresAt() {
		const room = await this.load();
		return room ? room.expires_at : null;
	}
}
