// Códigos de sala en Base32 de Crockford: sin I, L, O ni U para que no se confundan al dictarlos.
// Mantener igual que pcsx2/Recording/NetplayRoomCode.cpp.
export const ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
export const CODE_LENGTH = 6;

export function generateRoomCode(randomBytes = (n) => crypto.getRandomValues(new Uint8Array(n))) {
	const bytes = randomBytes(CODE_LENGTH);
	let code = "";
	for (let i = 0; i < CODE_LENGTH; i++)
		code += ALPHABET[bytes[i] & 31]; // 256 es múltiplo de 32: sin sesgo
	return code;
}

// Acepta "k7p-q2m", "K7P Q2M", "K7PQ2M". Devuelve el código canónico o null si no es válido.
export function normalizeRoomCode(input) {
	if (typeof input !== "string")
		return null;
	let out = "";
	for (const ch of input.toUpperCase()) {
		if (ch === "-" || ch === " ")
			continue;
		let c = ch;
		if (c === "O")
			c = "0";
		else if (c === "I" || c === "L")
			c = "1";
		if (!ALPHABET.includes(c))
			return null;
		out += c;
	}
	return out.length === CODE_LENGTH ? out : null;
}

export function formatRoomCode(code) {
	return code.slice(0, 3) + "-" + code.slice(3);
}
