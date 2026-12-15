# Multips2 Lobby (servidor de salas)

Servidor mínimo y **gratuito** (Cloudflare Workers) para que dos PCs con Multips2 se encuentren por
internet con un código de sala de 6 caracteres (ej. `K7P-Q2M`). Solo intercambia las direcciones de
red de los dos PCs durante unos minutos; **la partida nunca pasa por aquí**.

- Cada sala se borra sola a los 10 minutos (3 minutos después de que entre el invitado).
- Plan gratuito de Cloudflare: 100.000 peticiones/día. Una conexión usa entre 10 y 600 (el anfitrión pregunta una vez por segundo mientras espera).
- Opcional: relé TURN de Cloudflare para redes que no permiten conexión directa (1.000 GB/mes gratis).

**Servidor oficial de Multips2:** `https://multips2-lobby.multips2-jmmz.workers.dev` (publicado el 15-dic-2026).

## Probar en tu PC (sin cuenta)
```sh
cd tools/multips2-lobby
npm test                      # pruebas de la lógica de salas (Node 20+)
npx wrangler dev              # servidor local en http://127.0.0.1:8787
```

## Publicarlo (una vez)
1. Crea una cuenta gratis en https://dash.cloudflare.com (el plan gratuito de Workers basta).
2. En esta carpeta:
   ```sh
   npx wrangler login
   npx wrangler deploy
   ```
   Al final muestra la dirección, por ejemplo `https://multips2-lobby.TU-USUARIO.workers.dev`.
3. Pon esa dirección en `DEFAULT_LOBBY_URL` (`pcsx2/Recording/NetplayLobby.h`) o, para probar, en la
   variable de entorno `MULTIPS2_LOBBY`.

### Relé TURN (opcional, para NAT difíciles)
En el panel de Cloudflare, sección *Realtime* (TURN), crea una clave TURN. Copia su ID y su token y guárdalos como secretos
(nunca en el código):
```sh
npx wrangler secret put TURN_KEY_ID
npx wrangler secret put TURN_KEY_API_TOKEN
```
Sin estos secretos el servidor funciona igual, solo sin relé.

## API
| Ruta | Cuerpo | Respuesta |
|---|---|---|
| `POST /v1/rooms` | `{"v":1,"info":{...}}` | `201 {"code","token","ttl_ms"}` |
| `POST /v1/rooms/:code/join` | `{"v":1,"info":{...}}` | `200 {"token","host_info"}` · `404` no existe · `409` llena |
| `POST /v1/rooms/:code/ice-servers` | `{"token"}` | `200 {"stun":[{host,port}],"turn":[{host,port,username,credential}]}` |
| `POST /v1/rooms/:code/description` | `{"token","description"}` | `200` |
| `GET /v1/rooms/:code/peer?token=` | — | `200 {"info","description"}` · `204` aún no |
| `POST /v1/rooms/:code/close` | `{"token"}` | `200` |

El cuerpo es JSON aunque llegue como `application/x-www-form-urlencoded` (así lo envía `HTTPDownloader` de PCSX2).
