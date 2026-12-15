# Cómo jugar en red con Multips2 (versión de prueba)

> Estado: **prueba temprana** (fase 2). Por ahora funciona en red local (misma casa/Wi-Fi) con 2 jugadores.
> La conexión se activa con una variable de entorno; más adelante habrá un menú "Netplay" dentro del programa.

## Cómo funciona
Los dos PCs ejecutan el **mismo juego al mismo tiempo**. Por la red solo viajan los botones del mando de cada jugador.
Como los dos emuladores reciben exactamente los mismos botones en el mismo frame, los dos ven la misma partida.

- El **anfitrión** (host) es el **Jugador 1**. Usa su mando como Mando 1.
- El **invitado** es el **Jugador 2**. Usa *también* su mando como Mando 1 en su PC; Multips2 lo envía como Mando 2.
- Hay un pequeño retardo (por defecto 3 frames ≈ 0,05 s) para que los botones lleguen a tiempo.

## Requisitos (iguales en los dos PCs)
| Qué | Por qué |
|---|---|
| La **misma versión** de Multips2 (mismo `pcsx2-qtx64.exe`) | Otra versión emula distinto y la partida se separa. |
| El **mismo ISO** del juego (compara su SHA-1) | Un ISO distinto = otro juego. |
| La **misma BIOS** (tu propia BIOS, de tu consola) | Igual que arriba. |
| Las **mismas opciones de emulación** (sección `[EmuCore]` del `PCSX2.ini`) | Los gráficos (resolución, GPU) **sí** pueden ser distintos. |
| **Memory cards iguales** (por ejemplo, las dos nuevas/vacías) | Si una tiene partidas guardadas y la otra no, el juego hace cosas distintas. |
| En `PCSX2.ini`, `[Pad2]` con `Type = DualShock2` | Sin un Mando 2 conectado el juego no ve al segundo jugador. |
| Un mando conectado en cada PC como **Mando 1** (`SDL-0`) | Es el mando de cada jugador. |

Recomendado: zona muerta del stick (`Deadzone`) en `0.15` para que el cursor no se mueva solo.

## Paso a paso (red local)
1. **Anfitrión**: busca su IP con `ipconfig` (ej. `192.168.1.9`).
2. **Anfitrión** abre una terminal (`cmd`) en la carpeta del programa y ejecuta:
   ```bat
   set MULTIPS2_NETPLAY=host:2626
   set MULTIPS2_DELAY=3
   pcsx2-qtx64.exe -- "C:\ruta\al\juego.iso"
   ```
   La primera vez Windows pregunta por el **firewall**: marca *Redes privadas* (y *Públicas* si tu red está como pública) y pulsa *Permitir*.
   En pantalla aparece: `Netplay: anfitrion (Jugador 1), esperando al invitado...`. El juego espera hasta 5 minutos.
3. **Invitado** hace lo mismo pero con la IP del anfitrión:
   ```bat
   set MULTIPS2_NETPLAY=join:192.168.1.9:2626
   set MULTIPS2_DELAY=3
   pcsx2-qtx64.exe -- "D:\ruta\al\juego.iso"
   ```
4. Cuando se conectan aparece `Netplay: conectado` y el juego arranca en los dos PCs a la vez.
5. En el juego, el Jugador 2 se une como en una consola real (por ejemplo, pulsando **Start** en la pantalla de selección de jugadores).

## Por internet
- **Hoy:** instala [Tailscale](https://tailscale.com) en los dos PCs (gratis), entra con la misma cuenta y usa `join:<IP de Tailscale del anfitrión>:2626` (la IP empieza por `100.`).
- **En desarrollo (fase 5):** sala con código (`sala` / `sala:K7P-Q2M`), sin instalar nada más. Ver [FASE5-INTERNET.md](FASE5-INTERNET.md).

## Si algo falla
| Problema | Solución |
|---|---|
| `se perdio la conexion con el otro PC` | Revisa el firewall del anfitrión y que los dos estén en la misma red. |
| El selector o el personaje se mueve solo | Sube la zona muerta del stick (`Deadzone = 0.15`) y usa la versión más reciente. |
| Las dos pantallas muestran cosas distintas | Algo no es igual: ISO, BIOS, memory cards u opciones de `[EmuCore]`. Cierra los dos y revisa la tabla de requisitos. |
| El Jugador 2 no hace nada | Comprueba `[Pad2] Type = DualShock2` en los dos PCs y que el invitado tenga un mando como Mando 1. |

## Detalles técnicos (para desarrolladores)
- Código: `pcsx2/Recording/Netplay.cpp` / `.h`. Gancho en `VMManager::Internal::PollInputOnCPUThread()`.
- Sincronización *lockstep* con retardo: la entrada local del frame `N` se aplica en el frame `N + MULTIPS2_DELAY` en los dos PCs. Cada frame espera la entrada del otro.
- UDP, puerto por defecto 2626. Cada paquete repite las últimas 16 entradas, así que perder un paquete no importa.
- Antes de leer los mandos se restaura su estado real (`Netplay::BeforePoll`), porque las fuentes de entrada solo informan cambios.
