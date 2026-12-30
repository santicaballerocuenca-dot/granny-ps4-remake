# Granny: PS4 Remake (OpenOrbis C++)

Port/remake nativo en **C++** para **PlayStation 4** compilado con **OpenOrbis PS4 Toolchain v0.5.4 + LLVM 18**, con soporte para **pantalla dividida de 1 a 4 jugadores**, **iconos de DualShock 4** y **5 modos de juego**.

## Descarga directa (`.pkg`)
- Página web de descarga: https://santicaballerocuenca-dot.github.io/granny-ps4-remake/
- Release directo: https://github.com/santicaballerocuenca-dot/granny-ps4-remake/releases/latest/download/Granny_PS4_Remake.pkg

## Características
- **1080p / 60 FPS** nativo sobre `libSceVideoOut` y `libScePad`.
- **Pantalla dividida local 1–4 jugadores** (hot-join en partida).
- **5 Modos de Juego:**
  1. **Modo Normal (Co-op 5 Días)**
  2. **Modo Speedrun (Casa Sola 1v1v1v1)**
  3. **Modo Infección (1 Día + Granny IA)**
  4. **Modo Infección con Jugador (1 Día)**
  5. **Modo Jugador (Asimétrico 1 Granny vs 3 Supervivientes, 5 Días)**
- **4 Dificultades** (`Easy / Normal / Hard / Extreme`) que escalan velocidad de Granny y duración de stuns (`120s / 60s / 30s / 15s`) para todas las Grannys (IA y jugador).

## Compilación
Requiere **OpenOrbis PS4 Toolchain v0.5.4** y **LLVM 18** (`clang++`, `ld.lld`):
```powershell
.\build_ps4_pkg.ps1
```
