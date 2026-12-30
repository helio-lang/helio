# Proposal · Terminal tic-tac-toe

Build a two-player, turn-based tic-tac-toe game entirely in Helio. The game
should run in an ordinary terminal using line input and plain text output.

## Scope

- Display a 3×3 board with numbered empty squares (1–9).
- Alternate X and O after each valid move.
- Reject nonnumeric input, out-of-range choices, and occupied squares without
  changing turns. Handle end of input by exiting cleanly.
- Detect wins across rows, columns, and diagonals, and detect a draw when the
  board fills without a winner.
- Offer a replay prompt after a completed game and exit cleanly on decline.

## Suggested design

Use a fixed-size array for the board and small functions for rendering, move
validation, and outcome detection. Represent empty squares and players with
simple values and document the convention. Use the existing `io` module for
line input and output and the text parsing facilities for move selection.
Keep the initial version in `main.hlo`; split out board logic if it improves
readability. All paths should use public Helio features.

## Acceptance criteria

- Build and run with the Helio compiler from a clean checkout.
- Exercise a row, column, and diagonal win, a draw, invalid input, an occupied
  square, replay, and end of input.
- Document how to build and play in a cookbook lesson when the game is written.

## Deferred ideas

Computer opponents, terminal colors, screen clearing, and real-time input are
outside the initial scope. No C bindings or language changes are expected.
