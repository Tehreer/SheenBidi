# C Code Style

Read this before writing or changing any C code under `Headers/` or `Source/`.

No automated formatter is configured. These rules apply to all new and rewritten code. Some older
code does not follow them yet; do not reformat code your change does not otherwise touch. Where
these rules are silent, match the nearest file.

## Language: C89

The library targets **strict C89**. CI enforces it (`-ansi -pedantic`, `-std=c89`,
`CMAKE_C_STANDARD=90` with extensions off).

- Use `/* */` comments only, never `//`
- Declare variables at the start of a block
- Use braced `case` blocks to introduce locals inside `switch` (see `Source/API/SBCodepoint.c`)
- `stdint.h` fixed-width types are acceptable (`SBInt8`, `SBUInt32`, etc.)
- C11 atomics are feature-detected at compile time (`Source/API/SBBase.h`); do not assume C11 for
  portable logic
- No VLAs, compound literals outside macros, or other C99+ features
- The library depends on `stddef.h`, `stdint.h`, `stdlib.h` and `string.h`. The only other
  system headers are `assert.h` (`Source/API/SBAssert.h`), `stdio.h` (logging, `Source/API/SBLog.h`)
  and the platform atomics and threading headers in `Source/Core/`. Add no others.

## Formatting

- **4 spaces** indentation, no tabs
- **K&R braces:** opening `{` on the same line as the function or control statement
- **`switch`:** `case` labels indented one level under `switch`; multi-statement cases use braced
  blocks
- Spaces around binary operators (`==`, `&&`, `||`)
- Align consecutive assignments in struct initialization and typedef blocks
- Line limit of 100 columns. Wrap continuation lines greedily: fit as many parameters or arguments
  on each line as the limit allows.

```c
SB_INTERNAL void SBCodepointSkipToStart(const void *buffer, SBUInteger length,
    SBStringEncoding encoding, SBUInteger *index)
{
    /* Index MUST be valid */
    SBAssert(*index < length);

    switch (encoding) {
    case SBStringEncodingUTF8: {
        const SBUInt8 *codeUnits = buffer;
        SBUInteger startIndex = *index;
        /* ... */
        break;
    }
    default:
        break;
    }
}
```

## Declarations and Assignments

- Declare each variable in the innermost block that needs it.
- At the top of a block, put declarations with initializers first.
- A function call may initialize a declaration only when its arguments use nothing but parameters
  and literals, never another local. A call that takes a local (even one initialized from a field)
  is assigned below the declarations.
- Treat sibling values (start/end, first/last, value/otherValue, count/otherCount) the same way:
  either all are initializers, or all are assigned side by side below.
- Below the initialized declarations come the uninitialized ones, then a blank line, then their
  assignments.

```c
SBUInteger startEntryIndex = SplitEntry(manager, startIndex);
SBUInteger endEntryIndex = SplitEntry(manager, endIndex);
```

## Expressions and Control Flow

- **No nested calls.** Never pass a function call or function-like macro (such as `ListGetRef`) as
  an argument to another call; store the result in a variable first. A single call inside an `if`
  or `while` condition is fine.
- Use helper variables to keep lines short.
- **Hoist loop-invariant values.** Read a call, macro or field whose value stays the same during a
  loop into a variable before the loop, not in the loop condition. Values the loop changes (such as
  the size of a list it removes from) stay in the condition.
- **Single exit.** No early returns, including guard returns in `void` functions. A value function
  keeps one result variable and returns it on the last line. Trivial one-expression accessors are
  exempt.
- `break` inside a loop body is fine when it lets the loop condition drop a found/done flag.
- **At most 3 levels of nested blocks**, not counting the function body. An `else if` chain counts
  as one level. Split into helper functions beyond that.
- Write binary searches by hand instead of calling `bsearch`.

## Changing Lists

When an internal algorithm mutates a `List` (`Source/Core/List.h`), prefer one forward loop that
changes the target list in place.

- Do not measure in one pass and apply in a second; that repeats the same scan.
- Do not collect results in an auxiliary list or scratch array and splice them in; each extra heap
  owner is another lifetime that can leak.
- Fewer list calls through bulk reserve and `memcpy` does not justify either design. If the choice
  between fewer calls and no auxiliary allocation matters, raise it in review.

## Naming

| Kind | Convention | Example |
|------|------------|---------|
| Public functions, types, macros | `SB` + PascalCase | `SBAttributeRegistryCreate`, `SBBidiTypeL` |
| Opaque references | `SB` + Name + `Ref` | `SBParagraphRef` |
| Internal structs | `_Tag` + short name + `Ref` | `BidiChain`, `BidiChainRef` |
| Internal functions | PascalCase module prefix | `InitializeList`, `BidiChainAdd` |
| Private struct fields | Leading `_` | `_base`, `_algorithm` |
| Local variables | camelCase | `isInitialized`, `startEntryIndex` |
| Boolean locals | `is` prefix | `isAllocated`, `isEnsured` |
| Config macros | `SB_CONFIG_*` | `SB_CONFIG_UNITY` |

Names must say what they refer to:

- No bare position words. Use `startIndex`, `endIndex`, `lowIndex`, `firstEntry`, not `start`,
  `end`, `low`, `first`.
- No generic nouns. Use `attributeItem`, `attributeInfo`, `entryCount`, `codepointSequence`, not
  `item`, `info`, `count`, `sequence`.
- Public API parameter names stay as they are in the public headers.

## Module Boundaries

- Public declarations live in `Headers/SheenBidi/SB*.h`. Internal struct layouts and helpers live
  in `Source/API/SB*.h` and other `Source/*/` headers. Never expose internal struct definitions in
  public headers.
- A struct member starting with `_` is private to the declaring module: only its own `.c` file may
  read or write it.
- Only the owning module may modify any struct member. Other internal modules may read members that
  have no `_` prefix. If another module needs a change, add an internal function to the owner.

## File Layout

Order within a `.c` file:

1. Includes
2. All types (structs, enums, typedefs), before any function
3. All `static` functions
4. All `SB_INTERNAL` functions, in the order of their declarations in the internal header
5. All `SB_PUBLIC` functions, in the order of the public header

Check every `.c` file you touch against its headers before asking for review or committing. When
refactoring, reorder as a separate step so the diff under review stays readable.

Use section banners in larger files: `/* ========= Section Name ========= */`

## Include Order

**Public headers** include siblings as `<SheenBidi/SBBase.h>` and wrap declarations in
`SB_EXTERN_C_BEGIN` / `SB_EXTERN_C_END`.

**`.c` implementation files:**

1. Standard headers (`<stddef.h>`, `<stdlib.h>`, …)
2. Internal module headers via angle brackets: `<API/...>`, `<Core/...>`, `<UBA/...>`, `<Data/...>`
3. Quoted local companion: `#include "SBCodepoint.h"`

Files of the experimental text API include `<API/SBBase.h>` first and wrap everything after it,
standard headers included, in `#if SB_TEXT_API_SUPPORTED` … `#endif` (see
`Source/Text/TextBuffer.c`).

## Header Guards

| Scope | Pattern | Example |
|-------|---------|---------|
| Public | `_SHEENBIDI_<NAME>_H` | `_SHEENBIDI_ATTRIBUTE_REGISTRY_H` |
| Internal | `_SB_INTERNAL_<NAME>_H` | `_SB_INTERNAL_LIST_H` |
| Umbrella | `_SHEENBIDI_H` | `Headers/SheenBidi/SheenBidi.h` |

## Visibility

- `SB_PUBLIC`: exported public API (in `Headers/SheenBidi/`)
- `SB_INTERNAL` / `SB_PRIVATE`: internal symbols; `static` in unity builds

Optional APIs are gated with `#if SB_TEXT_API_SUPPORTED` … `#endif` in public headers.

## Comments

- Apache 2.0 license block at the top of every file except the generated ones in `Source/Data/`
- **Public API:** Doxygen `/** ... */` with `@param` and `@return`; backtick-quoted type names
- **Internal functions:** a short summary comment at most, with no `@param` or `@return` blocks
- **Implementation:** `/* ... MUST ... */` before `SBAssert` calls
- **Generated data blocks:** `/* DATA_BLOCK: -- 0x0000..0x000F -- */`

```c
/**
 * Creates an attribute registry from an array of attribute infos.
 *
 * @param attributeInfos
 *      Pointer to an array of `SBAttributeInfo` entries.
 * @return
 *      A reference to the attribute registry instance, or `NULL` on failure.
 */
SB_PUBLIC SBAttributeRegistryRef SBAttributeRegistryCreate(...);
```

## Typedef and Enum Patterns

Fixed-width aliases with column-aligned names:

```c
typedef int8_t                      SBInt8;
typedef uint32_t                    SBUInt32;
```

Enum constants with a separate typedef (not a combined `typedef enum`):

```c
enum {
    BidiFlagNone   = 0x00,
    BidiFlagSingle = 0x01
};
typedef SBUInt8 BidiFlag;
```

Struct with tag, short name and pointer typedef:

```c
typedef struct _BidiChain {
    SBBidiType *types;
    SBLevel *levels;
    /* ... */
} BidiChain, *BidiChainRef;
```

Boolean constants:

```c
enum { SBFalse = 0, SBTrue = 1 };
typedef SBUInt8 SBBoolean;
```

Statement macros use `do { ... } while (0)`:

```c
#define SetItemValue(list_, index_, value_)             \
do {                                                    \
    CheckItemIndex(list_, index_),                      \
    (list_)->items[index_] = value_;                    \
} while (0)
```

## Generated Files

Files in `Source/Data/` (such as `BidiTypeLookup.c`) are generated and carry a `DO NOT EDIT!!`
banner. When Unicode data changes, regenerate them with `Tools/Generator`; never hand-edit them.
