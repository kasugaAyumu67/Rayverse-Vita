# Rayverse Vita

Port de Rayman 1 para PC (v1.21, RayVerse) a PS Vita, con ultrawide sin estirar. Todo se compila con GitHub Actions.

> Este repo no incluye los datos del juego. Necesitas tu propia copia legal de Rayman 1 para PC (v1.21, por ejemplo la de GOG).

- `engine/`: motor de RayVerse con el ultrawide del port Android (base del port).
- `vita-stub/`: prueba mínima de toolchain (fase 0).
- `docs/PLAN.md`: plan, piezas a portar y fases.
- `.github/workflows/vita.yml`: build del VPK.

Estado: fase 0 (toolchain). El motor todavía no compila para Vita.
