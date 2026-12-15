import { test } from "node:test";
import assert from "node:assert/strict";
import { generateRoomCode, normalizeRoomCode, formatRoomCode, ALPHABET } from "../src/room-code.js";
import { Room, ROOM_TTL_MS, AFTER_JOIN_TTL_MS } from "../src/room.js";
import { parseTurnServers } from "../src/ice.js";

class MemoryStorage {
	constructor() { this.map = new Map(); }
	async get(k) { return structuredClone(this.map.get(k)); }
	async put(k, v) { this.map.set(k, structuredClone(v)); }
	async deleteAll() { this.map.clear(); }
}

function makeRoom() {
	let t = 1_000_000;
	let n = 0;
	const storage = new MemoryStorage();
	const room = new Room(storage, () => t, () => `tok${n++}`);
	return { room, storage, advance: (ms) => { t += ms; } };
}

test("códigos de sala", () => {
	for (let i = 0; i < 200; i++) {
		const c = generateRoomCode();
		assert.equal(c.length, 6);
		for (const ch of c) assert.ok(ALPHABET.includes(ch));
		assert.equal(normalizeRoomCode(formatRoomCode(c)), c);
	}
	assert.equal(normalizeRoomCode("k7p-q2m"), "K7PQ2M");
	assert.equal(normalizeRoomCode("K7P Q2M"), "K7PQ2M");
	assert.equal(normalizeRoomCode("oil-abc"), "011ABC");
	assert.equal(normalizeRoomCode("ABCDEU"), null); // U no existe
	assert.equal(normalizeRoomCode("ABC"), null);
	assert.equal(normalizeRoomCode("ABCDEFG"), null);
	assert.equal(normalizeRoomCode(42), null);
});

test("flujo completo anfitrión ↔ invitado", async () => {
	const { room } = makeRoom();
	const c = await room.create({ v: 1, info: { game: "SLES-50877" } });
	assert.equal(c.status, 201);
	const host = c.body.token;

	assert.equal((await room.peer(host)).status, 204);

	const j = await room.join({ v: 1, info: { game: "SLES-50877" } });
	assert.equal(j.status, 200);
	assert.deepEqual(j.body.host_info, { game: "SLES-50877" });
	const guest = j.body.token;

	assert.equal((await room.join({ v: 1 })).status, 409, "solo un invitado");
	assert.equal((await room.peer(guest)).status, 204, "el anfitrión aún no publicó");

	assert.equal((await room.setDescription({ token: host, description: "a=host" })).status, 200);
	assert.equal((await room.setDescription({ token: guest, description: "a=guest" })).status, 200);
	assert.deepEqual((await room.peer(guest)).body, { info: { game: "SLES-50877" }, description: "a=host" });
	assert.equal((await room.peer(host)).body.description, "a=guest");

	assert.equal((await room.peer("otro")).status, 403);
	assert.equal((await room.close({ token: guest })).status, 200);
	assert.equal((await room.peer(host)).status, 404);
});

test("validaciones", async () => {
	const { room } = makeRoom();
	assert.equal((await room.create({ v: 2 })).status, 400);
	assert.equal((await room.create({ v: 1, info: "x" })).status, 400);
	assert.equal((await room.create({ v: 1, info: { big: "x".repeat(2000) } })).status, 400);
	assert.equal((await room.join({ v: 1 })).status, 404);
	const { body } = await room.create({ v: 1 });
	assert.equal((await room.create({ v: 1 })).status, 409);
	assert.equal((await room.setDescription({ token: body.token, description: "" })).status, 400);
	assert.equal((await room.setDescription({ token: body.token, description: "x".repeat(5000) })).status, 400);
	assert.equal((await room.setDescription({ token: "mal", description: "x" })).status, 403);
	assert.equal(await room.isValidToken(body.token), true);
	assert.equal(await room.isValidToken(""), false);
});

test("la sala caduca", async () => {
	const { room, advance } = makeRoom();
	const { body } = await room.create({ v: 1 });
	advance(ROOM_TTL_MS - 1);
	assert.equal((await room.peer(body.token)).status, 204);
	advance(1);
	assert.equal((await room.peer(body.token)).status, 404);

	await room.create({ v: 1 });
	await room.join({ v: 1 });
	advance(AFTER_JOIN_TTL_MS);
	assert.equal((await room.join({ v: 1 })).status, 404, "tras unirse dura menos");
});

test("TURN: solo UDP", () => {
	const r = parseTurnServers([
		{ urls: ["stun:stun.cloudflare.com:3478"] },
		{
			urls: ["turn:turn.cloudflare.com:3478?transport=udp", "turn:turn.cloudflare.com:3478?transport=tcp",
				"turns:turn.cloudflare.com:5349?transport=tcp", "turn:turn.cloudflare.com:443?transport=udp"],
			username: "u", credential: "p",
		},
	]);
	assert.deepEqual(r, [
		{ host: "turn.cloudflare.com", port: 3478, username: "u", credential: "p" },
		{ host: "turn.cloudflare.com", port: 443, username: "u", credential: "p" },
	]);
	assert.deepEqual(parseTurnServers(undefined), []);
});
