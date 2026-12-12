# Compilar Multips2 en Windows

Pasos mecánicos: los puede hacer Hermes. Basado en la guía oficial de PCSX2 (wiki "12 Building on Windows").

## 1. Instalar (una sola vez)
1. **Visual Studio 2022 (17.13 o más nuevo) o 2026 Community**, con la carga de trabajo **"Desarrollo para el escritorio con C++"** (incluye el Windows SDK). Hace falta una versión reciente porque la solución es `PCSX2_qt.slnx`.
2. **Git para Windows**.

## 2. Descargar el código
```bat
cd C:\Proyectos\MiProyecto\Multips2
git clone https://github.com/juanmanuelmeneseszapata-bot/Multips2.git codigo
cd codigo
```

## 3. Dependencias
1. Ir a https://github.com/PCSX2/pcsx2-windows-dependencies/releases y descargar el `.7z`/`.zip` de **x64** de la versión más reciente. Los paquetes de *tools* y *symbols* no hacen falta.
2. Descomprimirlo dentro de `codigo\`. Debe aparecer una carpeta `codigo\deps`.
3. (Opcional) Descargar los dos `.zip` de https://github.com/PCSX2/pcsx2_patches/releases y ponerlos **sin descomprimir** en `codigo\bin\resources`.

## 4. Compilar
1. Abrir `PCSX2_qt.slnx` con Visual Studio.
2. Arriba elegir la configuración **Release** y la plataforma **x64**, y luego *Compilar → Compilar solución*.
3. El ejecutable queda en `codigo\bin\` (`pcsx2-qt.exe`).

Desde la terminal ("Developer Command Prompt for VS"):
```bat
msbuild PCSX2_qt.slnx /p:Configuration=Release /p:Platform=x64 /m
```

## 5. Probar
Abrir `pcsx2-qt.exe`, elegir tu BIOS y arrancar un juego. Si arranca, la fase 0 está completa.

**Si falla:** guarda la salida completa de la compilación en `build-log.txt` dentro de `C:\Proyectos\MiProyecto\Multips2\` y avísame. Hermes puede generar ese archivo con:
```bat
msbuild PCSX2_qt.slnx /p:Configuration=Release /p:Platform=x64 /m > ..\build-log.txt 2>&1
```
