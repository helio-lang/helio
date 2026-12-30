# 09 · Build an expense summary

This project combines modules, validation, a growable collection and file
input. Each input line is an expense in whole cents. Using cents avoids
rounding when adding amounts. The complete files are
[main.hlo](projects/expenses/main.hlo) and
[amounts.hlo](projects/expenses/amounts.hlo). Build from the repository root.

## Start with one amount

Read `parse_amount` in `amounts.hlo`. It uses the concise `line.parse_int()`
receiver, converts absence of an integer into an explicit error with
`? else return err("invalid integer")`, then checks that the value is between
0 and 1,000,000 cents with another contextual `err`. Its final `ok(amount)`
supplies the successful result type. The result carries either the amount or a
message. The limit is a rule for this project. Try predicting the result for
`"42"`, `"-1"` and `"4.2"`.

The entry point imports the module and calls its public function through
`amounts.parse_amount`. In `main.hlo`, the first loop reads one line at a time.
Successful amounts go into `entries`; failures are reported with line numbers.
The program closes the file before returning status 1 for invalid records.
Missing arguments produce status 2. File access failures trap in the runtime.

## Build the summary

The second loop adds the stored amounts. Before adding, it checks whether the
sum would exceed the largest signed integer. The program prints the number
of entries and the total in cents. Run both a valid and an invalid input:

```sh
(
    set -eu
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    ./helio build doc/cookbook/projects/expenses/main.hlo -o "$work/expenses"
    printf '125\n300\n' > "$work/input"
    "$work/expenses" "$work/input"
    printf '125\nbad\n1000001\n' > "$work/input"
    status=0
    "$work/expenses" "$work/input" || status=$?
    printf 'status: %s\n' "$status"
)
```

The valid run prints

```text
entries: 2
total cents: 425
```

The invalid run writes `line 2: invalid integer` and
`line 3: amount out of range` to stderr. The shell then prints `status: 1`.

## Extend it

1. Add a zero amount to the valid input. Predict the count and total, then run it.
2. Change the maximum accepted amount in `parse_amount`. Test the boundary and
   one cent above it in a temporary input file.
3. Add a largest-expense calculation to the second loop. Decide how to report
   an empty input before reading an element. Check the empty file as well.
4. Add a summary file using `file_open_write` and `file_write`. Choose a path
   inside the temporary directory, close the output, and inspect its contents.
   Opening for writing truncates an existing file.

The project retains all valid amounts in memory for the second pass. If you
only need a count and total, try computing them while reading instead.
The [project checks](../../tests/book-projects.sh) exercise valid input,
invalid records and missing arguments with isolated temporary files.

## Try a second project: terminal tic-tac-toe

The [terminal tic-tac-toe project](projects/tic-tac-toe/README.md) is a complete
interactive game that uses fixed arrays, functions, `option` parsing, and input
validation. Build it and start a game from the repository root:

```sh
./helio build doc/cookbook/projects/tic-tac-toe/main.hlo -o tic-tac-toe
./tic-tac-toe
```

Squares are numbered `1` through `9` in reading order. Player X starts, and
players alternate entering a square until someone completes a row, column, or
diagonal, or the board fills for a draw. Invalid input and occupied squares
print a message and ask the same player again. After a result, answer `y` or
`n` at the replay prompt; end of input exits cleanly.

Read `main.hlo` next to the [project README](projects/tic-tac-toe/README.md).
The board is a `[int; 9]` array holding `0` for empty, `1` for X, and `2` for
O. `render` prints the numbered board, `has_win` checks the eight winning
lines, and the main loop changes players only after a valid move. The
[project checks](../../tests/book-projects.sh) drive scripted games that cover
wins, a draw, rejected input, replay, and end of input.

Try these extensions after the first game:

1. Add a win counter for X and O that survives a replay.
2. Display whose turn it is inside the board or prompt and keep it consistent
   after invalid input.
3. Extract the win lines into a function that takes one player and returns a
   boolean, then check both players at the end of a move.
