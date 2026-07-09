# Chess (raylib)

A local two-player chess game in C with [raylib](https://www.raylib.com/). Logic, rendering, and input live in separate modules with public APIs documented in Doxygen-style comments under `include/`.

## Requirements

- GCC
- raylib 6 (Arch: `sudo pacman -S raylib`)

## Build and run

```bash
make          # binary -> build/bin/chess
make run
make clean    # removes build/
```

Run from the project root so `assets/pieces/` resolves correctly.

## Controls

- **Click** a piece to select it, then **click** a highlighted square to move.
- **Drag** after selecting (move mouse ~8px while holding) for pendulum-style movement.
- Dropping on an illegal square **keeps the piece selected** so you can try again.
- **Custom cursor**: arrow, open hand over movable pieces, closed fist while dragging.
- Legal squares show dots (rings for captures); hovered legal square glows green.
- **Promotion** picker in the side panel when a pawn reaches the last rank
- **R** or click the board after game over to restart
- **+** / **-** to resize (Small through **4K** — up to ~3000×2048)
- **Scroll** the move history with the mouse wheel over the history panel
- **H** or **Hint** button — shows the AI's suggested move (cyan/green highlight)
- **T** or **Theme** button — cycle visual themes (Classic, Neon, Forest, Ocean, Candy)
- **M** or **Sound** button — mute/unmute effects
- **A** or **Mode** button — cycle: 2-player → vs AI (you white) → vs AI (you black) → **AI vs AI**
- **<** / **>** or **`[`** / **`]`** — adjust AI difficulty (Casual → Expert)

## Project layout

```
chess/
├── Makefile
├── README.md
├── Doxyfile           # optional API docs (doxygen)
├── include/           # public headers (documented APIs)
│   ├── types.h
│   ├── board.h
│   ├── moves.h
│   ├── game.h
│   ├── notation.h
│   ├── input.h
│   ├── render.h
│   ├── sound.h
│   ├── ai.h
│   ├── theme.h
│   └── engine.h
├── src/               # implementation (.c only)
│   ├── main.c
│   ├── board.c
│   ├── moves.c
│   ├── game.c
│   ├── notation.c
│   ├── input.c
│   ├── render.c
│   ├── sound.c
│   ├── ai.c
│   ├── theme.c
│   └── engine.c
├── build/             # generated (gitignored)
│   ├── obj/
│   └── bin/chess
└── assets/pieces/     # optional PNG textures
```

## Architecture

```
main.c
  ├── input   — drag-and-drop, promotion UI, restart
  ├── render  — raylib drawing, themes, scrollable panel, custom cursor
  ├── theme   — board/piece/UI color palettes
  ├── sound   — procedural SFX (no audio files)
  ├── ai      — built-in minimax + optional Stockfish UCI
  ├── engine  — Stockfish subprocess (UCI)
  └── game    — move application, result, SAN history
        ├── moves     — generation, checks, legality filter
        ├── board     — position, square helpers
        └── notation  — SAN formatting
```

**Dependency rule:** `types` → `board` → `moves` ↔ `game` → `notation`. UI layers (`input`, `render`) sit above `game` and must not contain chess rules.

## Piece rendering

Default: **side-view pixel-art sprites** (fill / shade / outline pixels).

Optional PNGs in `assets/pieces/` (`w_pawn.png` … `b_king.png`). All twelve must exist or the game stays in sprite mode.

## Rules

Legal moves, check/checkmate/stalemate, castling, en passant, promotion. Moves appear in **SAN** in the side panel (`1. e4 e5`, with `+` / `#`).

## Sound

Procedural sound effects (no audio files needed):

| Event | Sound |
|-------|-------|
| Select piece | Short click |
| Move | Soft tap |
| Capture | Thud |
| Castle | Double knock |
| Check | Rising alert |
| Checkmate | Chord fanfare |
| Stalemate | Descending tone |
| Promotion | Rising sparkle |
| Invalid drop | Low buzz |
| Hint | Bright two-note chime |
| New game / restart | Three-note arpeggio |

## Themes

Five built-in themes change the board, pieces, panel, and highlights:

**Classic** · **Neon** · **Forest** · **Ocean** · **Candy**

Press **T** or click the theme button in the side panel.

## AI opponent

Toggle mode from the side panel (or press **A**). Cycles through:

1. **2 Player** — local hot-seat (default)
2. **Vs AI (You White)** — you play white, AI plays black
3. **Vs AI (You Black)** — you play black, AI plays white
4. **AI vs AI** — watch both sides play (draws end the game automatically)

### Strength levels (1–10)

Use **<** / **>** or **`[`** / **`]`**:

| Level | Name | Engine |
|-------|------|--------|
| 1–2 | Casual / Easy | Built-in (depth 1–2, some randomness) |
| 3–6 | Novice → Strong | Built-in minimax (depth 3–6) |
| 7–10 | Expert → Elite | **Stockfish** if installed, else built-in depth 6 |

Install Stockfish on Arch for master-strength play:

```bash
sudo pacman -S stockfish
```

The game auto-detects Stockfish at startup. Levels 7+ show `Stockfish` in the difficulty label when available.

### Draw rules (fixes AI vs AI loops)

Games now end on **threefold repetition**, the **50-move rule**, and **insufficient material**. The built-in AI also avoids shuffling into repetitions when possible.

## API documentation

Headers use Doxygen-style `@file`, `@brief`, and `@param` comments. Generate HTML docs:

```bash
doxygen Doxyfile   # output in docs/html/index.html
```
