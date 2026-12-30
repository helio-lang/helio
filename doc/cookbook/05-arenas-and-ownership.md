# 05A · Collections and automatic storage

Fixed arrays have a size known before the program runs. For a runtime size, use a growable array. Helio can supply an arena for local collections, or you can name one to control when its allocations are released.

## Understand an arena before using it

Think of an arena as a workspace for a particular task. Instead of allocating
several pieces of memory and remembering to free each one, you put them all in
an arena. When the task finishes, the workspace is discarded as a group.

```text
arena scratch starts
  scratch owns allocation A
  scratch owns allocation B
  owned handles and views access that storage
arena scratch ends
  A and B are reclaimed together
```

The `arena scratch { ... }` block establishes a *lexical lifetime*: the visible
region of source code in which the workspace is active. The compiler helps
prevent references from being used after its lifetime, and generated code
performs teardown. A garbage-collected runtime would typically identify
unreachable objects during execution; Helio instead releases the arena at
the appropriate scope exit, so there is no need to trace reachable objects.
Concatenation and interpolation inside an arena produce temporary strings
that are reclaimed with it. Outside an arena, Helio checks where the bytes
are used to decide when to release them.

### Print a temporary message

When you pass an interpolated string directly to `println` outside a loop,
Helio can tell that the printed message will never be needed again. If no
explicit arena is in scope, the function gets a private arena for those
messages. The two calls below share it. Returning from `report` releases it.

```helio
import io;

func report(id: int) {
    io.println("Processing $id");
    io.println("Finished $id");
}

func main() {
    report(7);
}
```

```text
Processing 7
Finished 7
```

Try storing the first message in a local binding and printing that binding.
Both messages still use the private arena. If you return the binding or a
slice of it, Helio can copy the bytes into storage supplied by the caller.

Tuple declarations and assignments with string leaves use the same storage
rules. A destructured string printed locally can use function or iteration
storage, and a returned string binding is copied for the caller when needed.
A destructured string retained in an owned array or retained by a callee stays
valid after its producing scope ends; array writes copy its bytes into the
array's backing arena. Tuple-returning calls choose one caller destination from
how their string targets are used, and forwarding passes that destination
along. Temporary text built inside an explicit arena still cannot escape into
an outer binding or multiple-return shape. See the
[text tuple example](../examples/basics/tuple_text_assignment.hlo), the
[text return shapes example](../examples/functions/text_return_shapes.hlo),
and [tuple rules](../reference/concepts/tuple-assignment.md).

Run [local text and slices](../examples/memory/local-text.hlo) to see how
a local label can pass through another function and a slice. Change the
slice end from 3 to 2 and predict which printed lengths will change. The
lengths stay the same because the program measures the original label.

### Return a message to the caller

The function that calls `greet` knows how long it needs each greeting.
Helio passes that information to `greet` automatically. The first greeting
below survives the end of `scratch`. The other two are used only during
their own loop iterations.

```helio
import io;

func greet(name: string) -> string {
    "Hello, $name!";
}

func main() {
    var saved = "";
    arena scratch {
        saved = greet("Helio");
    }
    io.println(saved);
    for i in 0..2 {
        io.println(greet("guest $i"));
    }
}
```

```text
Hello, Helio!
Hello, guest 0!
Hello, guest 1!
```

Try changing the loop to build ten greetings. Each greeting goes directly
into the current iteration's storage. An ordinary function returning a
struct, fixed array, option, result, or multiple-return shape with string
leaves can also return strings this way. When a function explicitly promises
a scalar string or scoped result `in` a named arena, that promise still
determines its lifetime.

### Keep a label after a loop

Helio can release temporary text after each trip through a loop. In this
[example](../examples/memory/iteration-text.hlo), the first message is
printed immediately. The second goes into `last`, a variable declared
outside the loop.

```helio
import io;

func main() {
    var last = "";
    for i in 0..3 {
        io.println("item $i");
        last = "saved $i";
    }
    io.println(last);
}
```

```text
item 0
item 1
item 2
saved 2
```

The printed message is released at the end of each iteration, including
when you use `continue` or `break`. Each replacement of `last` uses the
function's arena. Those bytes accumulate until the function returns.
Try moving `last` and the final print inside the loop. Both strings can
then be released together after each pair of messages.

## Choose between an array, an owned handle, and a view

These types solve different problems. In particular, a view is not an array
with its length omitted from the type declaration.

| Type | Length | What happens when passed to a function? |
| --- | --- | --- |
| `[int; 3]` | Fixed at compile time | Copies all three values. |
| `owned[int]` | Can grow and shrink | Moves to an `owned[int]` parameter; a `view[int]` parameter requires an explicit `array.slice` view, though passing the owner directly is rejected with a suggestion. |
| `view[int]` | Chosen when sliced: the full owner or a subrange | Copies only the read-only access handle; both views refer to the same storage. |
| `arena` | Not a collection | Delegates access to allocate in the caller's arena. |

Use a fixed array for small, known-size value data. Use `owned[T]` for
arena-backed storage and `view[T]` when a function should read part or all of
that storage without taking ownership or copying the elements. When a
function reads the whole array, create a full view with
`array.slice(values)` and pass that view. Use the three-argument form for a
subrange. An owned array passed directly to a `view[T]` parameter is rejected
with a diagnostic suggesting `array.slice(...)`.

## Allocate a runtime-sized array

`array.alloc(arena_name, count, initial)` returns an `owned[T]` handle. Its initializer runs once, then is copied into each element. A `var` handle permits checked writes. Both owned handles and views have `.len` and checked reads. `array.slice(source)` creates a full read-only `view[T]` over `source` without moving the owner or copying elements, and `array.slice(source, start, end)` covers `[start, end)`.

Start with [allocation and moves](../examples/memory/arena_allocation_and_owned_moves.hlo) and [views and subslices](../examples/memory/read_only_views_and_subslices.hlo).

## Choose where storage lives

Ask who needs the data after the current task ends. A function can use
automatic storage for temporary collections. A loop can release temporary
storage after each iteration. When several functions must share allocations
until a particular point, name an arena and pass it to those functions.
When a fresh collection must leave a function, return its owned handle.

In this program, `samples` creates a fresh collection and grows it. The
caller receives the owner and can read the data after `samples` returns.
The second helper allocates in the caller's arena instead.

```helio
import array;
import io;

func samples() -> owned[int] {
    var values = array.alloc(1, 0);
    array.array_push(values, 9);
    values;
}

func fill(destination: arena) -> owned[int] in destination {
    array.alloc(destination, 2, 7);
}

func main() {
    val values = samples();
    io.println(values[1]);
    arena scratch {
        val shared = fill(scratch);
        io.println(shared[0]);
    }
}
```

```text
9
7
```

The first collection grows when `array_push` adds an element. The caller
owns its storage. The second collection lives in `scratch` and is released
when that block ends. Trying to use `shared` outside the block would exceed
its scope. A view reads existing storage and cannot keep it alive on its own.

**Practice.** Change the initial length in `fill` to 3. Print the length
inside the block, then explain which storage is released at its closing brace.
See [fresh collections](../examples/memory/fresh-collections.hlo) and
[function text](../examples/memory/function-text.hlo) for additional traces.

## Grow a local collection

When you need a list only inside one function, let Helio provide the arena.
Start with an empty list, add a number, then build a label from bytes.

```helio
import array;
import buffer;
import io;

func main() {
    var values = array.alloc(0, 0);
    array.array_push(values, 42);
    val first = array.slice(values, 0, 1);
    val message = buffer.buffer_new();
    buffer.buffer_append(message, "answer");
    val line = buffer.buffer_with_capacity(0);
    buffer.buffer_append(line, buffer.buffer_string(message));
    io.println(buffer.buffer_string(line));
    io.println(first[0]);
}
```
```text
answer
42
```

In `array.alloc(0, 0)`, the first zero means no entries yet. The second tells
Helio that entries are integers. Use `var` so `array_push` can change the
length. The slice reads the first entry without copying it.

`buffer.buffer_new()` starts empty. Use `buffer.buffer_with_capacity(n)` when you can
estimate how many bytes you will append. A capacity of zero still allows
growth. Both handles can be `val` because appending changes the buffer
through the handle. `buffer_string` takes a snapshot.

For local use outside loops, Helio releases storage when the function exits.
Omitting the arena inside an explicit block still asks Helio to choose
the storage. Arrays may also hold strings or records containing strings.
You can return a [fresh owner](05-b-ownership.md#return-a-fresh-array-or-buffer). Its slice
cannot be returned on its own.

**Practice.** Push another number before taking the slice. Change the
slice to include both entries and print their sum. Try reserving six
bytes for the label and check that the output stays the same.

### Keep text from an array

Imagine saving a label before editing a list. A slice follows changes
to the slots it covers. Reading one slot gives you a value you can keep.

```helio
import array;
import io;

func labels() -> owned[string] {
    var rows = array.alloc(0, "");
    for i in 0..3 {
        array.array_push(rows, "row $i");
    }
    rows;
}

func main() {
    var rows = labels();
    val first = array.slice(rows, 0, 2);
    val saved = first[1];
    rows[1] = "edited";
    array.array_pop(rows);
    io.println(saved);
    io.println(array.array_pop(rows));
}
```
```text
row 1
edited
```

The empty string tells Helio what each slot holds. Each push saves the
bytes of the new label so they survive the loop and the return from
`labels`. The same rule covers strings inside records, fixed arrays and
the active part of an option or result. The first pop removes row 2.
The next pop returns the edited label. Neither changes the saved string.
Repeated edits can consume space until the backing arena is released.
The usual restriction on pushing temporary text from an explicit arena
still applies.

**Practice.** Print `first[1]` just before the first pop. Explain why it
differs from `saved`.

### Reclaim temporary collections in a loop

Suppose you process one row at a time. Each row needs a list of numbers
and a label. You want to remember just the final label.

```helio
import array;
import buffer;
import io;

func main() {
    var last = "";
    for row in 0..3 {
        var numbers = array.alloc(0, 0);
        array.array_push(numbers, row * 10);
        val label = buffer.buffer_new();
        buffer.buffer_append(label, "row $row");
        last = buffer.buffer_string(label);
        io.println(numbers[0]);
    }
    io.println(last);
}
```
```text
0
10
20
row 2
```

The list and byte buffer are used only during one trip through the loop.
Helio releases their storage before the next trip. `buffer_string` copies
the bytes, so the saved string can survive independently.

If you save the list or a slice in a variable declared outside the loop,
Helio keeps its backing storage until the function exits. In nested loops,
saving a slice in a variable declared inside the outer loop keeps the data
until that outer iteration ends. Try the [row and column example](../examples/memory/iteration-collections.hlo).
A slice keeps its original storage when a list grows into a larger allocation.

**Practice.** Declare a variable before the loop with
`var saved = array.slice(array.alloc(0, 0), 0, 0);`. After each push, assign
`saved = array.slice(numbers, 0, 1);`. Print `saved[0]` after the loop.
The final reading is 20. Earlier allocations also stay until function exit,
so prefer saving a single number when you only need that number.

### Allocate using a size decided at runtime

Suppose you calculate how many readings you will need. A fixed array annotation
cannot use an arbitrary variable as its length, but `alloc` can take a computed
count. The initial value tells Helio what its element type is. Use
`array_push` and `array_pop` to change the length later. Owned arrays also
accept zero-argument receiver spellings such as `readings.capacity` and
`readings.pop` (parentheses optional); `.pop` still requires a mutable `var`
binding, and `.capacity` reads without moving the owner. See
[call zero-argument receivers](04-b-io.md#call-zero-argument-receivers).

```helio
import array;
import io;

func samples(count: int) {
    arena scratch {
        var readings = array.alloc(scratch, count, 0);
        for i in 0..readings.len {
            readings[i] = i * 10;
        }
        io.println("length: ${readings.len}");
        for i in 0..readings.len { io.println(readings[i]); }
    }
}

func main() {
    samples(2);
    samples(3);
}
```

```text
length: 2
0
10
length: 3
0
10
20
```

Each call creates its own arena and reclaims that arena when it returns.
`owned[int]` is the type for both calls even though their lengths differ.
The same bounds checks apply as for fixed arrays. A negative count or invalid
index traps; an allocation of zero elements can be used but has no valid index.

## Grow a typed array

Suppose a sensor reports readings until someone turns it off. You know
each reading is an integer, but you cannot predict how many will arrive.
Start with an empty array and push (add) each reading at the end. Here a
loop stands in for the sensor.

```helio
import array;
import io;

func main() {
    arena day {
        var readings = array.alloc(day, 0, 0);
        for i in 1..4 {
            array.array_push(readings, i * 10);
        }
        io.println("size ${readings.len}, capacity ${array.array_capacity(readings)}");
        val first = array.slice(readings, 0, 1);
        io.println(array.array_pop(readings));
        readings[0] = 12;
        io.println(first[0]);
        io.println(readings.len);
    }
}
```

```text
size 3, capacity 4
30
12
2
```

The first zero in `array.alloc(day, 0, 0)` asks for zero readings. The second
sets the element type to `int`. The loop adds 10, 20 and 30. Capacity is
the number of slots available before the next allocation. It grows from
zero to one, two and then four. Only the first three slots contain readings.
Index 3 would fail the bounds check even with room for four.

Popping removes and returns the last reading, 30. Check `readings.len > 0`
before popping if the input might be empty. Both push and pop need a
`var` because they change the length. They leave you in charge of the same
handle. Use a matching value type or the compiler will reject the push.
For strings, use persistent values such as literals. Pushing temporary
arena text directly is rejected.

The view sees 12 because the write still uses the same storage. Try moving
the slice up to just after the first push (split the loop into three
pushes). The second push needs more space and copies the readings. The old
view now prints 10. Take a fresh slice after growth to read current data.
See [array growth and views](../reference/builtins/array-push.md).

### Observe a view after growth

An array can grow into new storage. A view retains its original storage and
length across growth. Take a new slice when you need to see the new length.
The [collection text example](../examples/memory/collection-text.hlo)
also saves a string before replacing and popping elements. The saved
string keeps its value. Bytes can remain allocated until the arena ends.

```helio
import array;
import io;

func main() {
    var values = array.alloc(2, 7);
    val old = array.slice(values, 0, 2);
    array.array_push(values, 9);
    io.println(old.len);
    io.println(old[0]);
    io.println(values.len);
}
```

```text
2
7
3
```

Two arena parameters can refer to the same arena. The
[alias example](../examples/memory/multiple-arena-aliases.hlo) passes
`memory` twice. Both allocations live until `memory` ends. Try tracing
which parameter each allocation uses and which arena releases it.

## Practice

- Allocate an array of a calculated size and fill it with squares.
- Collect even numbers from 1 through 10 in a growable array. Pop them until the array is empty. Predict their order and check whether capacity changes.

Next, [pass a view or move a handle](05-b-ownership.md).

## Import storage libraries

A library groups related operations under a shared name. `array` supplies
allocation, views, and growable typed arrays; `buffer` supplies reusable byte
buffers; `arena` supplies transferable arena owners and relocation. Import each
library you use before declaring functions. Their prefixes make the operation's
source visible at the call site. The `arena memory { ... }` block itself is
language syntax and does not need an import.

```helio
import arena;
import array;
import buffer;
import io;

func main() {
    val owner = arena.arena_new();
    arena memory in owner {
        var values = array.alloc(memory, 0, 0);
        array.array_push(values, 7);
        val message = buffer.buffer_new(memory);
        buffer.buffer_append(message, "Value: ");
        buffer.buffer_append(message, "${values[0]}");
        io.println(buffer.buffer_string(message));
    }
    arena.arena_destroy(owner);
}
```

```text
Value: 7
```

First, the program creates an owner, then borrows its arena inside the block.
The array and byte buffer allocate in that arena. Appending formatted text
builds a message, and printing reads a copied string. After the borrow ends,
explicit destruction consumes the owner and releases all its storage.
Automatic storage remains available: `array.alloc(0, 0)` and
`buffer.buffer_new()` let the compiler choose storage for local collections.

The old global calls, such as `alloc(...)` or `arena_new()`, are rejected.
Use the prefix even after importing the library. Qualification preserves the
same move and escape rules; it does not extend a value's lifetime.

Practice: change the example to use automatic storage, remove the owner and
explicit arena block, and keep its output unchanged. Then add a second array
item and include it in the message. Check the exact contracts in the
[arena](../reference/concepts/arena-library.md),
[array](../reference/concepts/array-library.md), and
[buffer](../reference/concepts/buffer-library.md) references.
