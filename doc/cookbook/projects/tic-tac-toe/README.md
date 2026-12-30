# Terminal tic-tac-toe

A two-player, turn-based tic-tac-toe game written entirely in Helio. It uses
line input and plain text output, so it runs in any ordinary terminal.

## Build and run

Run these commands from the repository root after building the compiler with
`make`:

```sh
./helio build doc/cookbook/projects/tic-tac-toe/main.hlo -o tic-tac-toe
./tic-tac-toe
```

For a one-off run without keeping the executable, use:

```sh
./helio run doc/cookbook/projects/tic-tac-toe/main.hlo
```

## Play

The board starts with numbered empty squares:

```text
 1 | 2 | 3
---+---+---
 4 | 5 | 6
---+---+---
 7 | 8 | 9
```

- Player X moves first, and players alternate after each valid move.
- Type a square number from `1` to `9` and press Enter. Numbers run left to
  right, top to bottom.
- Occupied squares display `X` or `O` instead of their number.
- Nonnumeric input, numbers outside `1`–`9`, and occupied squares are rejected
  with a message; the same player chooses again.
- A player wins by claiming a complete row, column, or diagonal. If all nine
  squares fill without a winner, the game is a draw.
- After a win or draw, answer `y` or `n` at `Play again? (y/n)` (`Y` and `N`
  also work). An invalid answer asks again. Declining prints `Goodbye.` and
  exits with status `0`.
- End of input at either a square prompt or the replay prompt prints
  `Input closed. Goodbye.` and exits cleanly with status `0`.

For a scripted example, X wins the top row and then declines a replay:

```sh
printf '1\n4\n2\n5\n3\nn\n' | ./tic-tac-toe
```

## How it works

`main.hlo` stores the nine cells in a fixed `[int; 9]` array. `0` means empty,
`1` means X, and `2` means O. `render` draws the board, `has_win` checks the
eight winning lines, and the main loop rejects bad moves without switching
players. It uses only public Helio features and the bundled `io` and `text`
standard-library modules.

## Limits

- Two human players share one terminal; there is no computer opponent.
- Input is line-oriented only. The game does not read single keypresses in real
  time and does not save games.
- Output is plain text with no screen clearing, colors, or animations.
- The board is fixed at 3×3; it cannot be resized or configured.
- The source targets the Helio version in this repository and requires the
  bundled standard library when building.

## Verification

`sh tests/book-projects.sh` builds the game and checks row, column, and
diagonal wins, a draw, invalid and occupied input, replay, and end of input.
