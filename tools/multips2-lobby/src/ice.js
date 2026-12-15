// Convierte la respuesta de Cloudflare TURN en una lista simple {host, port, username, credential}
// con solo entradas UDP, que es lo que admite libjuice.
export function parseTurnServers(iceServers) {
	const out = [];
	for (const server of iceServers ?? []) {
		if (!server.username)
			continue;
		for (const url of [].concat(server.urls ?? [])) {
			const m = /^turn:([^:?]+):(\d+)\?transport=udp$/.exec(url);
			if (m)
				out.push({ host: m[1], port: Number(m[2]), username: server.username, credential: server.credential });
		}
	}
	return out;
}
