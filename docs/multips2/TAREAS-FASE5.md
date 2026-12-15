# Fase 5: tareas para Nemotron (Hermes)

Reglas para todas las tareas:
- Rama `netplay-fase5`. Un commit por tarea, autor **juanmanuelmeneseszapata-bot**
  (`313188412+juanmanuelmeneseszapata-bot@users.noreply.github.com`). Sin líneas de coautoría ni menciones a IA.
- Cada `TODO(NEMOTRON-n)` del código dice qué hacer. Cuando termines una tarea, borra su TODO.
- **No cambiar** nada fuera de los archivos que nombra la tarea. No tocar `[EmuCore]` ni la lógica lockstep.
- Formato: `git clang-format HEAD~` antes de cada commit.
- Al terminar cada tarea: compilar en Visual Studio (Release x64), pegar el resultado de la prueba en el mensaje
  de entrega y avisar para que **Claude revise** antes de seguir con la siguiente.

Orden: 1 → 2 → 3 → 4 → 5 → (7 en paralelo, la hace el usuario) → 8 → 6.

---

## NEMOTRON-1 · Añadir libjuice v1.7.6 a `3rdparty`
- Copiar de https://github.com/paullouisageneau/libjuice (tag `v1.7.6`) solo: `include/`, `src/`, `LICENSE`,
  `CMakeLists.txt`, `cmake/` → `3rdparty/libjuice/`. Nada de `test/` ni `fuzzer/`.
- CMake (`cmake/SearchForStuff.cmake` o donde PCSX2 añade sus `3rdparty`): `set(NO_SERVER ON)`, `set(NO_TESTS ON)`,
  `add_subdirectory(3rdparty/libjuice EXCLUDE_FROM_ALL)` y enlazar `PCSX2` con `LibJuice::LibJuiceStatic`.
- Visual Studio: crear `3rdparty/libjuice/libjuice.vcxproj` copiando el estilo de otro proyecto C de `3rdparty`
  (por ejemplo `3rdparty/lzma`). Definiciones: `JUICE_STATIC;NO_SERVER;USE_NETTLE=0;WIN32_LEAN_AND_MEAN`.
  Añadirlo a `PCSX2_qt.slnx` y como referencia de `pcsx2.vcxproj`; añadir `ws2_32.lib;bcrypt.lib` al enlazador y
  `$(SolutionDir)3rdparty\libjuice\include` a los include de pcsx2. Definir `JUICE_STATIC` también en pcsx2.
- Añadir `Recording\NetplayIce.cpp` a `pcsx2/CMakeLists.txt`, `pcsx2.vcxproj` y `.filters` (igual que `NetplayLobby.cpp`).
- Añadir `netplay_ice_tests.cpp` a `tests/ctest/core/CMakeLists.txt`.
- **Prueba:** compila sin errores ni avisos nuevos. En Linux/CI: `ctest -R core_test` pasa `NetplayIce.*`.

## NEMOTRON-2 · Transporte UDP
- Archivo nuevo `pcsx2/Recording/NetplayUdpTransport.cpp` (añadirlo a CMake/vcxproj/filters).
- Implementar `CreateUdpTransport()` declarado en `NetplayTransport.h` moviendo ahí `OpenSocket`, `CloseSocket`,
  `sendto`/`recvfrom` y `WSAStartup` de `Netplay.cpp`. Anfitrión: `peer_ip` vacío → aprende la dirección del primer paquete.
- `Describe()` devuelve `"directa"`. `IsConnected()` = ya conoce al otro PC.
- **Prueba:** ninguna todavía (se prueba en la 3).

## NEMOTRON-3 · `Netplay.cpp` usa `Transport`
- Sustituir `s_socket`/`s_peer` por `static std::unique_ptr<Transport> s_transport`.
- `SendInputs()` → `s_transport->Send(buf, off)`. `ReceiveInputs()` → `while (s_transport->Receive(&pkt))` con la
  misma validación de cabecera que hoy.
- En la espera de cada frame, si `s_transport->HasFailed()` → `Disable("se perdio la conexion con el otro PC")`.
- `host:` / `join:` crean el transporte con `CreateUdpTransport()`. Todo lo demás igual.
- **Prueba (obligatoria):** torre ↔ portátil por LAN con `host:2626` / `join:192.168.1.9:2626`, TimeSplitters
  2 jugadores, 10 minutos sin desincronizar. Igual que la fase 2.

## NEMOTRON-4 · Cliente del servidor de salas
- Completar los `TODO(NEMOTRON-4a…g)` de `pcsx2/Recording/NetplayLobby.cpp`. El protocolo está arriba en `NetplayLobby.h`
  y en `tools/multips2-lobby/README.md`.
- JSON siempre con `rapidjson` (ya está en `3rdparty`), nunca concatenando texto.
- **Prueba:** en la torre, `cd tools/multips2-lobby && npx wrangler dev`, y un pequeño programa o test que cree sala,
  se una desde otra instancia, publique descripciones y las lea. Pegar la salida.

## NEMOTRON-5 · Modo sala en `Netplay::Initialize()`
- Nuevas opciones de `MULTIPS2_NETPLAY`: `sala` (crear) y `sala:<codigo>` (unirse). URL del servidor:
  `MULTIPS2_LOBBY` o `DEFAULT_LOBBY_URL`.
- Pasos (cada uno con mensaje en pantalla vía `Host::AddKeyedOSDMessage("Multips2Netplay", ...)`):
  1. `LobbyClient::CreateRoom` / `JoinRoom` con `LobbyInfo{protocol, build, serial, crc}` (serial y CRC de `VMManager::GetDiscSerial()` / `GetDiscCRC()`; build de `BuildVersion::GitHash`).
  2. Anfitrión: mostrar `Sala: K7P-Q2M` durante todo el tiempo de espera (duración 300 s) y escribir el código
     también en `multips2-sala.txt` junto al ejecutable, para copiarlo fácil.
  3. `IceTransport::Create(lobby.GetIceConfig())`, esperar `IsGatheringDone()` (máx. 10 s), `PublishDescription()`.
  4. Cada 1 s `PollPeerDescription()` hasta tenerla (anfitrión: hasta 10 min; invitado: 30 s) → `SetRemoteDescription()`.
  5. Esperar `IsConnected()` (máx. 20 s). Mostrar `Netplay: conectado (<Describe()>)`. `lobby.Close()`.
  6. Si falla: `Disable("no se pudo conectar por internet. Prueba Tailscale: ver docs/multips2/NETPLAY.md")`.
- La espera inicial ya ocurre dentro de `OnFrame()` en el frame 0 (igual que hoy el anfitrión espera al invitado).
- **Prueba:** con `wrangler dev` en la torre y `MULTIPS2_LOBBY=http://192.168.1.9:8787`, partida por LAN usando `sala` / `sala:CODIGO`.
  Debe mostrar `directa (misma red)`.

## NEMOTRON-6 · Retardo automático
- Tras conectar y antes del frame 0: 20 paquetes de ping/pong (tipo de paquete nuevo, misma `MAGIC`, sube `PROTOCOL_VERSION` a 2).
- `delay = clamp(ceil((rtt_medio / 2) / ms_por_frame) + 1, 2, 12)`. Lo decide el anfitrión y lo envía al invitado.
  `MULTIPS2_DELAY` sigue mandando si está puesto.
- **Prueba:** LAN → 2. Con datos móviles anotar el valor elegido y si se siente bien.

## TAREA DEL USUARIO-7 · Publicar el servidor de salas ✅ (15-dic-2026)
- Publicado en `https://multips2-lobby.multips2-jmmz.workers.dev` y puesto en `DEFAULT_LOBBY_URL`.
- Pendiente opcional: clave TURN (ver `tools/multips2-lobby/README.md`).

## NEMOTRON-8 · Prueba real por internet
- Torre en casa (anfitrión) ↔ portátil conectado a los **datos móviles del celular** (invitado).
- Anotar: ruta (`internet P2P` o `rele TURN`), retardo elegido, 10 minutos de TimeSplitters sin desincronizar.
- Si sale `rele TURN` o falla, probar también con otra red Wi-Fi. Pegar los registros (`emulog.txt`, líneas `Multips2`).
