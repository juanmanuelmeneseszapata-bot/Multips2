# Multips2 — Netplay P2P para PCSX2
**Estado:** borrador para aprobación · 12-dic-2026 · Solo diseño, sin código aún.

## 1. Qué vamos a construir (en simple)
Un fork de PCSX2 (licencia GPLv3) que añade **"Crear sala / Unirse a sala"**. Los dos PCs ejecutan el **mismo juego al mismo tiempo**; lo único que viaja por la red son los **botones del mando** de cada jugador (unos pocos bytes por frame). Como ambos emuladores reciben exactamente las mismas entradas en el mismo frame, los dos ven la misma partida.

- **Multijugador local a distancia:** el host es Mando 1, el invitado es Mando 2 (con multitap, hasta 4–8).
- **Juego de 1 jugador compartido:** misma técnica; el invitado ve la partida y puede "tomar el mando" si el host se lo pasa.
- **Sin servidor:** el host crea la sala y el invitado se conecta directo (estilo mods coop de Elden Ring).
- **Nunca** se distribuyen BIOS ni ISOs. Cada jugador usa los suyos; el programa solo compara huellas (hash).

## 2. Lo que encontré en PCSX2 (versión actual)
- Última versión de desarrollo: **v2.9.226** (commit `cf68d51`, 10-dic-2026). Estable: serie 2.8 (ago-2026).
- **PCSX2 no tiene netplay oficial** y no hay uno mantenido hoy. Hubo intentos antiguos de la época de los plugins (PCSX2 1.x) que ya no funcionan con la versión actual.
- **El punto de enganche ya existe.** PCSX2 trae "Input Recording" (grabar/reproducir partidas para TAS), que hace justo lo que necesitamos: **reemplazar los botones de cada frame**.
  - `pcsx2/VMManager.cpp` → `VMManager::Internal::PollInputOnCPUThread()`: se llama **una vez por frame** (desde `VSyncStart` en `pcsx2/Counters.cpp`). Ahí el comentario del código dice literalmente: *"los datos del PAD ya se leyeron para este frame, podemos leerlos o sobrescribirlos"*.
  - `pcsx2/Recording/PadData.h` → `PadData` empaqueta el estado de un mando (botones + analógicos, ~18 bytes) y tiene `OverrideActualController()` para inyectarlo.
  - `pcsx2/SIO/Pad/Pad.h` → `Pad::GetPad(port, slot)` / `SetControllerState(...)` para leer/escribir mandos.
  - `pcsx2/SaveState.h` → guardar/cargar estado (para sincronizar el arranque y recuperar desincronizaciones).
- Conclusión: el cambio en el núcleo del emulador es **pequeño** (un gancho en `PollInputOnCPUThread`). Casi todo el trabajo nuevo va en un módulo aparte `pcsx2/Netplay/`.

## 3. Arquitectura
```
 PC Host (JMMZ)                                  PC Invitado (JMMZV2)
 ┌──────────────────────┐   UDP: botones/frame   ┌──────────────────────┐
 │ PCSX2 + Netplay      │◄──────────────────────►│ PCSX2 + Netplay      │
 │  Mando local → P1    │                        │  Mando local → P2    │
 │  Gancho por frame:   │                        │  Gancho por frame:   │
 │  espera P1+P2 del    │                        │  espera P1+P2 del    │
 │  frame N → inyecta   │                        │  frame N → inyecta   │
 └──────────────────────┘                        └──────────────────────┘
```
**Módulos nuevos (`pcsx2/Netplay/`):**
1. **Session** — crear/unirse a sala, lista de jugadores, asignación de puertos de mando.
2. **Handshake** — antes de empezar compara: versión de Multips2, hash del ISO (CRC/serial + SHA-1), hash de BIOS, ajustes críticos. Si algo no coincide, explica qué y no arranca.
3. **Transport** — UDP propio y pequeño (secuencia + reenvío de las últimas entradas en cada paquete, así no hace falta TCP). Puerto por defecto 2626.
4. **InputSync (lockstep con retardo)** — cada jugador envía su mando del frame N+D (D = retardo, 2–4 frames). El emulador solo avanza el frame N cuando tiene las entradas de todos. Si falta alguna, espera (se ve como un pequeño tirón, no como desincronización).
5. **DesyncCheck** — cada 60 frames se compara un hash de la RAM del EE (32 MB). Si difiere → aviso y resincronización: el host envía su savestate al invitado.
6. **UI (Qt)** — menú "Netplay": Crear sala, Unirse (IP:puerto o código), retardo, chat mínimo, ping.

**Por qué lockstep y no rollback (por ahora):** rollback necesita guardar/cargar el estado completo varias veces por frame; un savestate de PS2 pesa decenas de MB y tarda demasiado. Lockstep con 2–4 frames de retardo es lo mismo que usa el netplay de Dolphin (GameCube/Wii) y en LAN/misma ciudad se siente bien. Rollback queda como fase opcional futura.

**Ajustes forzados durante netplay (para que ambos emuladores sean idénticos):** sin speedhacks de temporización (EE cycle rate/skip = 0), sin "Fast CDVD", sin cheats/parches distintos, mismo tipo de memory card (el host envía la suya al iniciar), sin guardar/cargar estado manual, velocidad limitada a 100%. El renderizado gráfico (Vulkan/DX/OpenGL, resolución) **sí** puede ser distinto en cada PC.

**Conexión por internet:** LAN primero. Internet: (a) abrir/UPnP del puerto UDP 2626 en el host, o (b) **Tailscale/ZeroTier** (recomendado: gratis, sin tocar el router, funciona como una LAN). Más adelante: perforación NAT (hole punching) con un servidor de "presentación" opcional.

## 4. Plan por fases
Cada fase termina con algo que se puede probar entre la torre (JMMZ) y el portátil (JMMZV2).

| Fase | Qué se hace | Cómo se prueba | ¿Hermes puede hacerlo? |
|---|---|---|---|
| **0. Preparación** | Fork en GitHub, compilar PCSX2 sin cambios en Windows (VS 2022 + deps). | El ejecutable compilado arranca un juego. | **Sí**: instalar VS/deps, compilar, leer errores de compilación. |
| **1. Prueba de determinismo** | Sin red: grabar una partida con Input Recording en la torre y reproducirla en el portátil. | Ambos llegan al mismo punto; hash de RAM igual. | **Sí**: ejecutar y comparar logs/hashes. |
| **2. Gancho + transporte LAN** | Módulo `Netplay/`, gancho en `PollInputOnCPUThread`, UDP, lockstep, menú básico (IP manual). | Juego versus 2 jugadores por LAN 10 min sin desincronizar. | Parcial: compilar y recoger logs. El código lo hago yo. |
| **3. Handshake y arranque sincronizado** | Comparación de versión/ISO/BIOS/ajustes, envío de memory card y savestate inicial. | Un ISO distinto es rechazado con mensaje claro. | **Sí**: calcular hashes, probar casos de error. |
| **4. Detección y recuperación de desync** | Hash de RAM cada 60 frames, resincronización por savestate. | Forzar desync (ej. cambiar un ajuste) y ver que se recupera. | **Sí**: correr pruebas largas y revisar logs. |
| **5. Internet** | Guía Tailscale/ZeroTier, UPnP opcional, medidor de ping, retardo automático. | Partida torre ↔ portátil por datos móviles/otra red. | **Sí**: instalar Tailscale, medir ping. |
| **6. Modo 1 jugador compartido** | Pasar el mando, modo espectador. | Invitado toma el control y lo devuelve. | Parcial. |
| **7. Publicación** | README en español/inglés, binarios en Releases (sin BIOS/ISOs), lista de juegos probados. | Un amigo lo descarga y conecta solo con la guía. | **Sí**: empaquetar, probar instalación limpia. |
| **8. Vista propia en pantalla dividida** | Cada PC recorta y amplía **solo su mitad** de la pantalla dividida a pantalla completa. Perfiles por juego (dónde está cada mitad); se combina con resolución interna alta y parches widescreen para que se vea nítido. | TimeSplitters 2 versus: cada uno ve solo su vista a pantalla completa. | **Sí**: medir coordenadas del corte por juego y probar. |
| **9. Mods coop para juegos de 1 jugador** | Por juego, no genérico: ingeniería inversa de la memoria del juego para crear/controlar un 2.º personaje (parches .pnach + gancho en Multips2). Empezar con **un juego piloto** que elijas. | El amigo controla su propio personaje dentro de la misma partida. | **Sí**: buscar direcciones de memoria con herramientas de depuración, probar parches. |
| *10. (Opcional)* | Rollback, más de 2 jugadores por multitap, salas con código. | — | — |

## 4b. Qué es genérico y qué es por juego (importante)
- **Funciona con todos los juegos (fases 0–7):** cualquier juego que ya tenga multijugador local (TimeSplitters, juegos de lucha, coop de 2 mandos) se juega por red como si estuvieran en el mismo sofá. Los juegos de 1 jugador se comparten: los dos ven la misma partida y se pasan el mando.
- **Pantalla dividida (fase 8):** se puede hacer casi genérico. Cada PC muestra solo la vista de su jugador, sin tocar el juego, solo recortando la imagen. Basta con un perfil pequeño por juego.
- **Personaje extra en juegos de 1 jugador (fase 9):** el juego no fue programado para un 2.º jugador, así que **no existe una forma automática** de añadirlo. Hay que modificar cada juego por dentro, como hacen los mods coop de Elden Ring, que son específicos de ese juego. Es posible, pero es trabajo de semanas por título. Por eso se hará juego por juego, empezando por uno piloto.

## 5. Riesgos conocidos
- **Algunos juegos pueden no ser deterministas** (dependen del reloj real o de tiempos de carga del disco). Por eso la fase 1 existe y por eso forzamos ajustes. Se mantendrá una lista de compatibilidad.
- **MTVU (VU1 en hilo aparte)**: debería ser determinista, pero se verificará en la fase 1; si no, se desactiva en netplay.
- **Seguir el ritmo de PCSX2**: el upstream cambia rápido. Mantener el cambio en el núcleo mínimo (1 gancho) hace fácil actualizar.
- **Legal**: GPLv3, el código fuente siempre público; nada de BIOS/ISOs ni enlaces a ellos.

## 6. Para empezar necesito
1. Tu aprobación de este diseño.
2. Conectar GitHub (para crear el fork `Multips2`) cuando quieras arrancar la fase 0.
