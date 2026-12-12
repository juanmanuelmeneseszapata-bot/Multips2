# Multips2

**Multips2** es un fork de [PCSX2](https://github.com/PCSX2/pcsx2) que añade **juego en red P2P (netplay)**: juega con un amigo a distancia los juegos de PS2 que tienen multijugador local (coop o versus) como si estuvieran en el mismo sofá, y comparte partidas de juegos de un jugador.

> Estado: **en desarrollo**. Primera versión de juego en red local (2 jugadores) en pruebas, en la rama `netplay-fase2`.

## Cómo funciona (resumen)
- Un jugador **crea la sala** (host) y el otro **se une** directo, sin servidor.
- Los dos ejecutan el mismo juego; por la red solo viajan los botones del mando.
- Ambos necesitan la **misma versión de Multips2**, **su propia BIOS** y **el mismo ISO** (se verifica por huella digital).

Diseño completo y plan por fases: [docs/multips2/DISENO-Y-PLAN.md](docs/multips2/DISENO-Y-PLAN.md)
Compilar en Windows: [docs/multips2/COMPILAR-WINDOWS.md](docs/multips2/COMPILAR-WINDOWS.md)
**Cómo jugar en red:** [docs/multips2/NETPLAY.md](docs/multips2/NETPLAY.md)

## Importante
- Este proyecto **no incluye ni enlaza BIOS ni juegos**. Debes usar los tuyos, obtenidos de tu propia consola y tus propios discos.
- Licencia **GPLv3**, igual que PCSX2 (ver `COPYING.GPLv3`).

## Créditos
- Basado en [PCSX2](https://pcsx2.net) y su equipo. README original: [README.PCSX2.md](README.PCSX2.md).
- Desarrollado con la colaboración de Claude (Anthropic).
