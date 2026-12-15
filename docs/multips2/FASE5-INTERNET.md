# Fase 5: jugar por internet con código de sala

**Estado:** diseño + esqueleto (15-dic-2026). Rama `netplay-fase5`. Lo marcado `TODO(NEMOTRON-n)` está en
[TAREAS-FASE5.md](TAREAS-FASE5.md).

## Qué verá el jugador
1. El anfitrión elige **Crear sala**. En pantalla aparece `Sala: K7P-Q2M` (6 caracteres, sin I/L/O/U para que no se confundan al dictarlos).
2. Se lo manda a su amigo por WhatsApp. El amigo elige **Unirse** y escribe `K7P-Q2M`.
3. Multips2 conecta los dos PCs y arranca la partida. Nadie abre puertos, ni toca el router, ni instala nada más.

Hasta que exista el menú, se activa igual que en la fase 2, con variables de entorno:
```bat
rem Anfitrión
set MULTIPS2_NETPLAY=sala
rem Invitado
set MULTIPS2_NETPLAY=sala:K7P-Q2M
```
`host:2626` y `join:IP:2626` siguen funcionando igual (red local y Tailscale).

## Cómo funciona
```
            (1) "tengo la sala K7P-Q2M, mis direcciones son..."   (2) "entro a K7P-Q2M, las mías son..."
 Anfitrión ─────────────────────────────► Servidor de salas ◄──────────────────────────────── Invitado
                                         (Cloudflare Worker,
                                          gratis, se borra en 10 min)
 Anfitrión ◄═══════════════ (3) partida directa PC a PC (UDP, hole punching) ═══════════════► Invitado
           ◄─ ─ ─ ─ ─ ─ ─ ─ (3b) si el NAT no deja: relé TURN de Cloudflare ─ ─ ─ ─ ─ ─ ─ ─►
```
1. **Servidor de salas** (`tools/multips2-lobby`): publicado en `https://multips2-lobby.multips2-jmmz.workers.dev`. solo guarda, durante unos minutos, las direcciones de red de cada PC bajo el código. Corre gratis en Cloudflare Workers (100.000 peticiones/día; una conexión usa como mucho unas 600).
2. **ICE con libjuice** (`pcsx2/Recording/NetplayIce.*`): cada PC averigua su dirección pública con STUN (`stun.cloudflare.com`, gratis) y prueba a la vez todas las combinaciones: misma red → directa por internet (hole punching) → relé TURN. Se queda con la primera que funciona.
3. **El lockstep de la fase 2 no cambia**: los mismos paquetes de mandos viajan por la ruta que ICE haya elegido. `Netplay.cpp` pasa a usar una interfaz `Transport` (UDP directo o ICE).

Antes de conectar, cada PC envía por el servidor su versión de Multips2 y el juego (serial + CRC). Si no coinciden, el invitado ve un mensaje claro (“el anfitrión juega a SLES-50877, tú a SLUS-20314”) en lugar de una partida desincronizada.

## Por qué esta opción
| Opción | Veredicto | Motivo |
|---|---|---|
| **ICE con libjuice** (STUN + hole punching + TURN) | **Elegida** | Biblioteca C pequeña (unos 20 archivos .c, sin dependencias), licencia MPL-2.0 compatible con GPLv3, la usa libdatachannel. Hace todo el trabajo difícil de NAT. Probada aquí: dos agentes se conectan y envían datos. |
| Señalización en Cloudflare Workers + Durable Objects | **Elegida** | Gratis, sin servidor que mantener, HTTPS. PCSX2 ya trae `HTTPDownloader` (WinHTTP/curl) y `rapidjson`: no hace falta ninguna dependencia nueva para hablar con él. |
| Relé TURN de Cloudflare | **Opcional** | 1.000 GB/mes gratis. Una partida gasta ~0,25 GB/hora por el relé (≈4.000 horas/mes). Solo se usa si la conexión directa falla. |
| GameNetworkingSockets (Valve) | Descartada | Muy pesada (protobuf + OpenSSL/libsodium; su P2P usa WebRTC) y **igual necesita un servidor de señalización propio**. Para mandar 18 bytes por frame no compensa. |
| UPnP (miniupnpc) | Descartada por ahora | No sirve detrás de CGNAT (muy común en Colombia), muchos routers lo traen apagado y abrir puertos automáticamente es un riesgo. ICE + TURN cubre esos casos. Se puede añadir después si las pruebas lo piden. |
| Intercambiar a mano códigos largos (sin servidor) | Descartada | Funciona sin servidor, pero cada uno debe copiar y pegar un texto de ~300 caracteres: no es “código de sala”. |
| **Tailscale / ZeroTier** | **Plan B** | Ya funciona hoy con la fase 2 (`join:100.x.y.z:2626`). Si ICE y TURN fallan, el mensaje de error lo sugerirá. |

## Privacidad y seguridad
- El servidor de salas ve las IP de los dos PCs durante como mucho 10 minutos y luego las borra. No guarda nada más.
- Cada sala tiene tokens secretos; sin token no se puede leer ni escribir en ella, ni pedir credenciales TURN.
- Los secretos de TURN viven solo en Cloudflare (`wrangler secret`), nunca en el código ni en el ejecutable.
- Adivinar un código al azar: 32⁶ ≈ 1.000 millones de combinaciones para salas que duran 10 minutos.
- Nunca se envían BIOS, ISOs ni partidas guardadas por el servidor.

## Pruebas previstas
1. Unitarias: `npm test` (servidor), `core_test` (códigos de sala; ICE en local cuando libjuice esté en `3rdparty`).
2. Torre en casa ↔ portátil con **datos móviles** (compartir internet del celular). Es la prueba real de NAT: el operador móvil casi siempre usa CGNAT.
3. Mirar en pantalla qué ruta se usó (`directa`, `internet P2P` o `relé TURN`) y el retardo.

## Riesgos
- **NAT simétrico en los dos lados** (algunos operadores móviles): no hay hole punching posible; hará falta TURN o Tailscale.
- **Latencia**: con lockstep, el retardo de entrada sube con el ping. Por eso la tarea NEMOTRON-6 calcula el retardo automáticamente. Bogotá ↔ Medellín debería ir bien; entre países se notará.
- **Firewall de Windows**: ICE usa un puerto UDP aleatorio; la regla por programa de la fase 2 (“Permitir”) lo cubre.
