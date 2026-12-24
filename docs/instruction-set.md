# Bond Virtual Machine Instruction Set

This document describes every instruction understood by the Bond Virtual Machine: what it does,
how it is encoded, what its operands mean, and how it changes the operand stack.

The authoritative list of opcodes is the `BOND_OPCODE_LIST` X-macro in
[`include/bond/types/opcodes.h`](../include/bond/types/opcodes.h). The semantics described here are
those implemented by `VM::ExecuteScriptFunction` in [`source/vm.cpp`](../source/vm.cpp). The
container format that holds the bytecode is described in [`cbo-file-format.md`](cbo-file-format.md).

## Contents

1. [Execution model](#1-execution-model)
2. [Notation and encoding](#2-notation-and-encoding)
3. [Instruction reference](#3-instruction-reference)
   - [Constants](#31-constants)
   - [Addresses](#32-addresses)
   - [Loads through an address](#33-loads-through-an-address)
   - [Stores through an address](#34-stores-through-an-address)
   - [Pushing frame values](#35-pushing-frame-values)
   - [Popping into the frame](#36-popping-into-the-frame)
   - [Block memory operations](#37-block-memory-operations)
   - [Stack manipulation](#38-stack-manipulation)
   - [Type conversions](#39-type-conversions)
   - [Pointer arithmetic](#310-pointer-arithmetic)
   - [In-place increment](#311-in-place-increment)
   - [Arithmetic](#312-arithmetic)
   - [Shifts and bitwise logic](#313-shifts-and-bitwise-logic)
   - [Negation and logical not](#314-negation-and-logical-not)
   - [Comparisons](#315-comparisons)
   - [Conditional branches](#316-conditional-branches)
   - [Unconditional branches](#317-unconditional-branches)
   - [Switches](#318-switches)
   - [Function invocation](#319-function-invocation)
   - [Function return](#320-function-return)
   - [Extended instructions](#321-extended-instructions)
4. [Appendix: opcode table](#4-appendix-opcode-table)

---

## 1. Execution model

The Bond VM is a stack machine. Each function invocation executes with three pieces of state:

- **`pc`**: the program counter, a byte offset into the function's code. Execution begins at 0.
- **`fp`**: the frame pointer. Parameters and locals are addressed relative to it.
- **`sp`**: the operand stack pointer. It points one past the top slot of the operand stack.

### Slots

Every entry on the operand stack occupies one **slot** of `BOND_SLOT_SIZE` (8) bytes, regardless
of its type. Values narrower than 32 bits are always widened to 32 bits on the stack. A 32-bit value
occupies the low-addressed 4 bytes of its slot. The upper 4 bytes are unspecified. The stack grows
toward higher addresses.

The exception is a struct value pushed by [`loadmem`](#loadmem), which occupies as many
consecutive slots as needed to hold it.

Addresses are pointer-sized: 4 bytes when compiling for 32-bit pointers, 8 bytes for 64-bit
pointers (`bondc -p32` / `-p64`, defaulting to the host). The compiler moves addresses with the
`*32` or `*64` instructions to match.

### Stack frames

The memory for a function invocation is laid out as follows, from lower to higher addresses:

```
              ┌───────────────────────────┐
              │  caller's operand stack   │
              ├───────────────────────────┤
              │  ...                      │
   fp - 24    │  parameter 2      (_p2)   │   Parameters: pushed by the caller,
   fp - 16    │  parameter 1      (_p1)   │   at negative offsets from fp
   fp -  8    │  parameter 0      (_p0)   │
   fp ──────► ├───────────────────────────┤
   fp +  0    │  local slot 0     (_l0)   │   Locals: at non-negative offsets
   fp +  8    │  local slot 1     (_l1)   │   from fp, localSize bytes in total
              │  ...                      │
              ├───────────────────────────┤ ◄── fp + localSize, rounded up to a slot
              │  operand stack            │
              │  ▼ grows toward higher    │
              │    addresses              │
              └───────────────────────────┘
```

- **Parameters** are at negative offsets. Parameter 0 is closest to `fp`. Each parameter's offset
  is the negated running total of the parameter sizes, each total rounded up to the parameter's
  alignment or 8, whichever is larger. A list of `int` parameters therefore lands at `fp - 8`,
  `fp - 16`, `fp - 24`, and so on.
- **Member functions** have an implicit `this` pointer at `fp - 8`, and their declared parameters
  start at `fp - 16`.
- **Locals** are allocated at non-negative offsets, each rounded up to a slot boundary.
- The **operand stack** of the invocation begins at `fp + localSize`, rounded up to a slot.

The `_p0`–`_p3` variants of the push instructions are one-byte shortcuts for the first four
parameter slots, and the `_l0`–`_l3` variants of the push and pop instructions are one-byte shortcuts
for the first four local slots. See [Function invocation](#319-function-invocation)
for how the caller sets up the parameters.

### Runtime checking

The VM does not verify types, alignment, memory bounds, stack underflow, or arithmetic exceptions
at run time. Bytecode that misuses an instruction (for example, dividing by zero or loading through
an invalid address) has undefined behaviour on the host, typically a crash. The only check is for
stack overflow, which raises an error. When the VM sets up an invocation's frame, it checks that:

- the locals and the function's maximum operand stack depth (the `stackSize` recorded in the CBO) fit
  in the remaining space of the VM stack;
- the calls in progress have not used more of the native stack than the limit set with
  `VM::SetNativeStackLimit`, since each invocation also uses some of the native stack.

When Bond is built with `BOND_INTERRUPTS_ENABLED`, an application can also interrupt running bytecode
with `VM::RequestInterrupt`, which raises an error. The VM notices the request at invocations and at
the instructions that the compiler closes loops with: `goto`, `ext` and the `if` branches, such as
`ifnzi` and `iflti`. It does not check for one at `brz`, `brnz`, `nbrz`, `nbrnz`, `lookupswitch` or
`tableswitch`, which the compiler only emits as forward branches.

---

## 2. Notation and encoding

### Instruction format

An instruction is a one-byte opcode followed by zero or more bytes of **operands** encoded in the
bytecode stream. This document uses *operand* for values in the instruction stream, and *stack
value* for values on the operand stack.

### Operand kinds

| Operand kind | Bytes | Meaning |
|---|---:|---|
| *(none)* | 0 | The instruction has no operands. |
| `char` | 1 | Signed 8-bit immediate. |
| `uchar` | 1 | Unsigned 8-bit immediate. |
| `short, char` | 3 | A signed 16-bit immediate followed by a signed 8-bit immediate. Used only by [`inci`/`incl`](#inci-incl). |
| `short, short` | 4 | Two signed 16-bit immediates. Used only by [`load32_ind`/`load64_ind`](#loadind), [`store32_ind`/`store64_ind`](#storeind), [`loadc_indx`/`load32_indx`/`load64_indx`](#loadindx) and [`storec_indx`/`store32_indx`/`store64_indx`](#storeindx). |
| `short, short, char` | 5 | Two signed 16-bit immediates followed by a signed 8-bit immediate. Used only by [`inci_ind`/`incl_ind`](#inci-incl-ind). |
| `short` | 2 | Signed 16-bit immediate. |
| `ushort` | 2 | Unsigned 16-bit immediate. |
| `value32 index` | 2 | Unsigned 16-bit index into the value32 table. The entry is used as raw 32 bits. |
| `value64 index` | 2 | Unsigned 16-bit index into the **value64 table**. The entry is used as raw 64 bits. |
| `off16` | 2 | Signed 16-bit branch offset, relative to the address immediately following the operand. |
| `ext index` | 2 | Unsigned 16-bit index into the function's own **extended instruction table**. Used only by [`ext`](#ext). |
| `string index` | 2 | Unsigned 16-bit index into the **string table**. |
| `name index` | 2 | Unsigned 16-bit index. In a CBO file it indexes the **qualified name table**. When the CBO is loaded, the `CboLoader` rewrites it as the index of the referenced data entry or function in the `CodeSegment`. |
| `lookupswitch table`, `tableswitch table` | variable | Padding to a 4-byte boundary, followed by an inline jump table. See [Switches](#318-switches). |

The value32, value64, string and qualified name tables form the constant table of the CBO file
that contains the function. The extended instruction table belongs to the function itself and
follows its code in the CBO file.

Multi-byte operands are stored in little-endian byte order in CBO files. Bond only supports
little-endian targets (`include/bond/conf.h` rejects others at compile time), so the VM reads
operands from the loaded bytecode without conversion.

### Far operands

`lea_fp`, the branches, and the memory instructions `loadmem`, `memcopy`, `memzero` and
`returnmem` encode their operand as a 16-bit immediate. When the operand doesn't fit in 16 bits (a
frame over 32 KB, a branch over more than 32 KB of code, or a size over 65535 bytes), the compiler
emits an [`ext`](#ext) instruction instead, whose entry in the function's extended instruction
table holds the instruction and its full 32-bit operand. `ext` is 3 bytes long, like the
instructions it replaces. The frame push and pop instructions have no far form; see
[`lea_fp`](#lea_fp).

### Stack notation

Stack effects are written in the form

```
..., value1, value2 → ..., result
```

where the top of the stack is on the right. `...` stands for the part of the stack that the
instruction doesn't touch. The stack value types are:

| Type | Meaning |
|---|---|
| `int`, `uint` | 32-bit signed or unsigned integer. `bool`, `char`, `uchar`, `short` and `ushort` values are widened to these on the stack. |
| `long`, `ulong` | 64-bit signed or unsigned integer. |
| `float`, `double` | 32-bit or 64-bit IEEE 754 floating point number. |
| `address` | A pointer-sized memory address. |
| `value32`, `value64` | Any 32-bit or 64-bit value whose interpretation doesn't matter to the instruction. |
| `slot` | Any single slot, regardless of type. |

### Entry format

Each instruction entry in the reference gives:

- **Format**: the mnemonic and the operands, written as `name:kind`.
- **Operands**: what each operand means.
- **Stack**: the stack transition.

Families of instructions that differ only in a built-in constant or a type are documented in one
entry, with a table that describes each opcode.

### Mnemonics

A mnemonic is built from up to three parts:

```
mnemonic := operation [type] ["_" variant]
```

- **Operation**: what the instruction does, such as `const`, `lea`, `load`, `store`, `push`, `inc`,
  `add`, `cmplt` or `iflt`. `lea` pushes an address without reading memory, and `load` reads the
  memory at an address. Relations are written `eq`, `ne`, `lt`, `le`, `gt` and `ge`, and truth
  tests `z` and `nz`. Conversions name both types instead, source first: `itoc`, `uitoul`, `dtof`.
- **Type**: what the operands are. It is one of two kinds:

  | Kind | Suffixes | Used when | Examples |
  |---|---|---|---|
  | Value type | `i`, `ui`, `l`, `ul`, `f`, `d` | the instruction interprets the bits | `addi`, `divui`, `cmpltd`, `inci`, `ptroffi` (the type of the index) |
  | Storage width | `c`, `uc`, `s`, `us`, `32`, `64`, `mem` | the instruction only moves the bits | `loaduc`, `push32`, `store64`, `return32`, `loadmem` |

  `i` and `l` also stand for the unsigned types, and for pointers of the same width, wherever
  signedness doesn't change the result (`addi`, `inci`, `cmpeqi`). `ui` and `ul` appear only where
  it does (`divui`, `cmpltui`, `rshui`). A read of a `c` or `s` width sign-extends and a read of a
  `uc` or `us` width zero-extends. A write of a `c` or `s` width truncates, so it has no unsigned
  form. An instruction that has only one form has no type (`dup`, `not`, `ptradd`, `ptrdiff`, `goto`).
- **Variant**: an operand built into the opcode, or the addressing form of a memory access,
  written after an underscore:

  | Variant | Meaning | Examples |
  |---|---|---|
  | `p0`–`p3`, `l0`–`l3` | a built-in parameter or local slot | `push32_p0`, `pop64_l2` |
  | `n1`, `0`, `1`, `2`, `4`, `8` | a built-in constant | `consti_n1`, `constd_1` |
  | `fp`, `g`, `str` | the address of a frame location, a global data entry or a string constant | `lea_fp`, `lea_g`, `lea_str` |
  | `o` | memory at the address on the stack plus a constant offset | `load32_o`, `store64_o` |
  | `x` | memory at the address on the stack plus an `int` index times a scale | `load32_x`, `storec_x` |
  | `ind` | memory at an address held in the frame plus a constant offset | `load64_ind`, `store32_ind` |
  | `indx` | memory at an address held in the frame plus an `int` index times a scale | `loadc_indx`, `store64_indx` |

  A new addressing form gets its own variant name. A form that combines two joins their names, as
  `indx` joins `ind` and `x`.

Because the variant follows an underscore, it never runs into a type suffix. The indirect form of
`inci` is `inci_ind`, not `inciind` or `inc32ind`.

---

## 3. Instruction reference

### 3.1 Constants

<a id="nop"></a>
#### `nop`

Does nothing.

| | |
|---|---|
| **Format** | `nop` |
| **Stack** | `... → ...` |

---

<a id="constc-constuc"></a>
#### `constc`, `constuc`

Push an 8-bit immediate constant.

| | |
|---|---|
| **Format** | `constc value:char` · `constuc value:uchar` |
| **Operands** | `value`: the constant. |
| **Stack** | `constc`: `... → ..., int` · `constuc`: `... → ..., uint` |

`constc` sign-extends `value` to 32 bits, and `constuc` zero-extends it.

---

<a id="consts-constus"></a>
#### `consts`, `constus`

Push a 16-bit immediate constant.

| | |
|---|---|
| **Format** | `consts value:short` · `constus value:ushort` |
| **Operands** | `value`: the constant. |
| **Stack** | `consts`: `... → ..., int` · `constus`: `... → ..., uint` |

`consts` sign-extends `value` to 32 bits, and `constus` zero-extends it.

---

<a id="const32-const64"></a>
#### `const32`, `const64`

Push a constant from the constant table.

| | |
|---|---|
| **Format** | `const32 index:value32 index` · `const64 index:value64 index` |
| **Operands** | `index`: the index of the constant in the value32 or value64 table. |
| **Stack** | `const32`: `... → ..., value32` · `const64`: `... → ..., value64` |

The bits of the table entry are pushed unchanged. The compiler uses these instructions for
`int`, `uint` and `float` constants (`const32`) and `long`, `ulong` and `double` constants
(`const64`) that have no shorter encoding.

---

<a id="consti"></a>
#### `consti_n1` … `consti_8`, `constl_n1` … `constl_8`

Push a small built-in integer constant.

| | |
|---|---|
| **Format** | `consti_<k>`, `constl_<k>` (no operands) |
| **Stack** | `consti_<k>`: `... → ..., int` · `constl_<k>`: `... → ..., long` |

| `int` opcode | `long` opcode | Pushes |
|---|---|---:|
| `consti_n1` | `constl_n1` | −1 |
| `consti_0` | `constl_0` | 0 |
| `consti_1` | `constl_1` | 1 |
| `consti_2` | `constl_2` | 2 |
| `consti_4` | `constl_4` | 4 |
| `consti_8` | `constl_8` | 8 |

The same opcodes are used for `uint` and `ulong` constants, whose bits are identical.

---

<a id="constf"></a>
#### `constf_0` … `constf_2`, `constd_0` … `constd_2`

Push a small built-in floating point constant.

| | |
|---|---|
| **Format** | `constf_<k>`, `constd_<k>` (no operands) |
| **Stack** | `constf_<k>`: `... → ..., float` · `constd_<k>`: `... → ..., double` |

| `float` opcode | `double` opcode | Pushes |
|---|---|---:|
| `constf_0` | `constd_0` | 0.0 |
| `constf_1` | `constd_1` | 1.0 |
| `constf_2` | `constd_2` | 2.0 |

---

### 3.2 Addresses

<a id="lea_fp"></a>
#### `lea_fp`

Push the address of a parameter or local.

| | |
|---|---|
| **Format** | `lea_fp offset:short` |
| **Operands** | `offset`: signed byte offset from `fp`. |
| **Stack** | `... → ..., address` |

Pushes `fp + offset`. A negative offset addresses a parameter and a non-negative one addresses a
local. The compiler uses it to take the address of a variable, to access struct parameters and
locals, and to pass the address of a return buffer to a function that returns a struct.

`lea_fp` is the only frame instruction that can be executed by [`ext`](#ext) with a 32-bit offset.
The compiler also uses it to read and write a variable whose offset doesn't fit in 16 bits: an
`ext` `lea_fp` followed by a [load](#load), and for a write, the value, an `ext` `lea_fp` and a
[store](#store). A compound assignment or increment of such a variable emits the `ext` `lea_fp`
once for the read and once for the write.

---

<a id="lea_g"></a>
#### `lea_g`

Push the address of a global data entry.

| | |
|---|---|
| **Format** | `lea_g name:name index` |
| **Operands** | `name`: the global variable or constant. In the CBO file it is an index into the qualified name table. The loader replaces it with the index of the data entry in the `CodeSegment`. |
| **Stack** | `... → ..., address` |

Loading fails with an error if the name can't be resolved to a data entry.

---

<a id="lea_str"></a>
#### `lea_str`

Push the address of a string constant.

| | |
|---|---|
| **Format** | `lea_str index:string index` |
| **Operands** | `index`: index of the string in the string table. |
| **Stack** | `... → ..., address` |

Pushes the address of the first character of the string. The loader null-terminates every string
in the table, so the result is a valid C string. String constants must not be modified.

---

### 3.3 Loads through an address

<a id="load"></a>
#### `loadc`, `loaduc`, `loads`, `loadus`, `load32`, `load64`

Replace an address with the value stored at that address.

| | |
|---|---|
| **Format** | `loadc`, `loaduc`, `loads`, `loadus`, `load32`, `load64` (no operands) |
| **Stack** | `..., address → ..., value` |

| Opcode | Reads | Pushes |
|---|---|---|
| `loadc` | signed 8-bit value | `int`, sign-extended |
| `loaduc` | unsigned 8-bit value | `uint`, zero-extended |
| `loads` | signed 16-bit value | `int`, sign-extended |
| `loadus` | unsigned 16-bit value | `uint`, zero-extended |
| `load32` | 32-bit value | `value32` |
| `load64` | 64-bit value | `value64` |

`bool` values are loaded with `loaduc`. Addresses are loaded with `load32` or `load64` depending on
the pointer size. The address must be suitably aligned for the type.

---

<a id="loado"></a>
#### `load32_o`, `load64_o`

Add a constant byte offset to an address, then replace it with the value stored at the result.

| | |
|---|---|
| **Format** | `load32_o offset:short`, `load64_o offset:short` |
| **Operands** | `offset`: signed 16-bit byte offset. |
| **Stack** | `..., address → ..., value` |

`load32_o offset` is equivalent to `ptradd offset; load32`, and `load64_o offset` to
`ptradd offset; load64`. The addition wraps like [`ptradd`](#ptradd). The compiler uses them to
read 32-bit and 64-bit fields, constant array elements and pointers at a nonzero offset that fits
in 16 bits. Smaller types and larger offsets keep `ptradd`. A compound assignment or increment
duplicates the base address and pairs `load32_o`/`load64_o` with
[`store32_o`/`store64_o`](#storeo) at the same offset (see the example there). When the address was
just pushed from the frame, the compiler uses [`load32_ind`/`load64_ind`](#loadind) instead.

---

<a id="loadind"></a>
#### `load32_ind`, `load64_ind`

Load indirectly through an address held in the frame: read the address, then push the value stored
at a constant byte offset from it.

| | |
|---|---|
| **Format** | `load32_ind frameOffset:short, offset:short`, `load64_ind frameOffset:short, offset:short` |
| **Operands** | `frameOffset`: signed 16-bit byte offset from `fp` of the address. `offset`: signed 16-bit byte offset from that address of the value. |
| **Stack** | `... → ..., value` |

`load32_ind frameOffset, offset` is equivalent to pushing the address at `fp + frameOffset` with
`push32` or `push64` (whichever has the pointer's width), then `load32_o offset`, or `load32` when
`offset` is 0. `load64_ind` is the same with `load64_o` or `load64`. The address is read at the
native pointer width, and the offset is added as by [`ptradd`](#ptradd).

The compiler uses them for a 32-bit or 64-bit value read through a pointer parameter or local, or
through `this`: `p->x`, `*p` and `p[k]` with a constant `k`. The frame offset must fit in 16 bits,
so a pointer local beyond 32 KB is read with an `ext lea_fp` and a load instead. Narrow values and
structs keep the separate instructions. A compound assignment or an increment reads the value with
`load32_ind`/`load64_ind` and writes it back with [`store32_ind`/`store64_ind`](#storeind), which
read the address again, unless [`inci_ind`/`incl_ind`](#inci-incl-ind) apply. The push and the load
are never fused when a branch can target the load.

---

<a id="loadx"></a>
#### `loadc_x`, `load32_x`, `load64_x`

Offset an address by a scaled `int` index, then replace both with the value stored at the result.

| | |
|---|---|
| **Format** | `loadc_x elementSize:short`, `load32_x elementSize:short`, `load64_x elementSize:short` |
| **Operands** | `elementSize`: the signed scale factor, normally the size of the array element. |
| **Stack** | `..., int, address → ..., value` |

`load32_x elementSize` is equivalent to `ptroffi elementSize; load32`, and likewise `loadc_x` for
`loadc` and `load64_x` for `load64`. The index is below the address, and it is sign-extended as by
[`ptroffi`](#ptroff). `loadc_x` reads a signed 8-bit value and sign-extends it to an `int`.

The compiler uses them to read a `char`, 32-bit or 64-bit array element, or the member at offset 0
of a struct element, at an index computed at run time: in a frame array, a global, a member, or
through a pointer that was itself loaded. When the address was just pushed from the frame, the
compiler uses [`loadc_indx`, `load32_indx` or `load64_indx`](#loadindx) instead. A member at a
nonzero offset is read with `ptroffi` and `load32_o`/`load64_o`. A `long` index, or a `uint` index
on 64-bit pointers, uses [`ptroffl`](#ptroff) and a separate load. `uchar`, `bool`, `short`,
`ushort` and struct elements, and addresses that are reused (compound assignment and `++`/`--`),
also keep `ptroffi`. Every byte type is stored with `storec`, since truncation doesn't depend on
the sign, but only `char` has a fused load, since `loadc` sign-extends and `loaduc` doesn't. Stores
have the same forms, [`storec_x`, `store32_x` and `store64_x`](#storex).

```
// char F(int i) { char[8] a = {}; return a[i]; }
     0: lea_fp      0
     3: memzero     8
     6: push32_p0
     7: lea_fp      0
    10: loadc_x     1
    13: return32
```

---

<a id="loadindx"></a>
#### `loadc_indx`, `load32_indx`, `load64_indx`

Load indirectly through an address held in the frame, at a scaled `int` index: read the address,
then replace the index with the value stored at the address plus the index times a scale.

| | |
|---|---|
| **Format** | `loadc_indx frameOffset:short, elementSize:short`, and likewise `load32_indx` and `load64_indx` |
| **Operands** | `frameOffset`: signed 16-bit byte offset from `fp` of the address. `elementSize`: the signed scale factor, normally the size of the array element. |
| **Stack** | `..., int → ..., value` |

`load32_indx frameOffset, elementSize` is equivalent to pushing the address at `fp + frameOffset`
with `push32` or `push64` (whichever has the pointer's width), then `load32_x elementSize`.
`load64_indx` is the same with `load64_x`, and `loadc_indx` with `ptroffi elementSize; loadc`: it
reads a signed 8-bit value and sign-extends it to an `int`. The address is read at the native
pointer width, and the index is sign-extended as by [`ptroffi`](#ptroff).

The compiler uses them for `p[i]` with an `int` index, where `p` is a pointer parameter or local,
or an array member of `this` at offset 0, and the element is a 32-bit or 64-bit value, a `char`, or
a struct whose member at offset 0 is read. The index is evaluated before `p` is pushed (see
[`ptroffi`](#ptroff)). The same exceptions as for [`load32_x`/`load64_x`](#loadx) apply, and a
pointer local beyond 32 KB keeps the separate instructions. `uchar` and `bool` elements keep
`ptroffi` and `loaduc`. The push and the load are never fused when a branch can target the load,
as in `(c ? p : q)[i]`, which uses `loadc_x`, `load32_x` or `load64_x` instead.

```
// int F(int *a, int i) { return a[i]; }
     0: push32_p1
     1: load32_indx -8, 4
     6: return32
```

---

<a id="loadmem"></a>
#### `loadmem`

Replace an address with a copy of the block of memory at that address.

| | |
|---|---|
| **Format** | `loadmem size:ushort` |
| **Operands** | `size`: the number of bytes to copy. A larger size is encoded with [`ext`](#ext). |
| **Stack** | `..., address → ..., value…` |

Copies exactly `size` bytes from `address` onto the operand stack, starting at the slot that held
the address. The result occupies `ceil(size / 8)` slots. Any remaining bytes of the last slot are
unspecified. The compiler uses `loadmem` to push a struct by value, for example as a function
argument, and passes the size of the struct.

> **Note:** The stack delta recorded for `loadmem` in `opcodes.h` is 0, which is exact for structs
> of at most 8 bytes. The real change is `ceil(size / 8) − 1` slots, and the code generator accounts
> for the additional slots itself.

---

### 3.4 Stores through an address

Every store takes its address on top of the value. The compiler evaluates the value of an
assignment before its target (see "Evaluation order" in
[`bond-grammar.md`](bond-grammar.md#7-evaluation-order)), so
the instructions that compute the address come right before the store, and the fused forms below
replace them.

<a id="store"></a>
#### `storec`, `stores`, `store32`, `store64`

Store a value at an address.

| | |
|---|---|
| **Format** | `storec`, `stores`, `store32`, `store64` (no operands) |
| **Stack** | `..., value, address → ...` |

| Opcode | Stack value | Writes |
|---|---|---|
| `storec` | `int` | the low 8 bits |
| `stores` | `int` | the low 16 bits |
| `store32` | `value32` | 32 bits |
| `store64` | `value64` | 64 bits |

There are no unsigned variants because truncation produces the same bits for signed and unsigned
values. When the value of an assignment is used, as in `x = *p = v`, the compiler copies it with
[`dup`](#dup) before it computes the address.

---

<a id="storeo"></a>
#### `store32_o`, `store64_o`

Store a value at a constant byte offset from an address.

| | |
|---|---|
| **Format** | `store32_o offset:short`, `store64_o offset:short` |
| **Operands** | `offset`: signed 16-bit byte offset. |
| **Stack** | `..., value, address → ...` |

Stores the value at `address + offset`. The addition wraps like [`ptradd`](#ptradd).
`store32_o offset` is equivalent to `ptradd offset; store32`, and `store64_o offset` to
`ptradd offset; store64`. The compiler uses them for 32-bit and 64-bit fields, constant array
elements and pointers at a nonzero offset that fits in 16 bits. When the address was just pushed
from the frame, the compiler uses [`store32_ind`/`store64_ind`](#storeind) instead.

A compound assignment or an increment needs the address twice. It duplicates the base address and
reads with [`load32_o`/`load64_o`](#loado) at the same offset. The new value is then above the
address, so a [`swap`](#swap) puts the address back on top before the store:

```
// struct T { int a; int b; T *n; }; void F(T *p, int v) { p->n->b += v; }   (64-bit pointers)
     0: load64_ind  -8, 8
     5: dup
     6: load32_o    4
     9: push32_p1
    10: addi
    11: swap
    12: store32_o   4
    15: return
```

---

<a id="storeind"></a>
#### `store32_ind`, `store64_ind`

Store indirectly through an address held in the frame: read the address, then store the value at a
constant byte offset from it.

| | |
|---|---|
| **Format** | `store32_ind frameOffset:short, offset:short`, `store64_ind frameOffset:short, offset:short` |
| **Operands** | `frameOffset`: signed 16-bit byte offset from `fp` of the address. `offset`: signed 16-bit byte offset from that address of the value. |
| **Stack** | `..., value → ...` |

`store32_ind frameOffset, offset` is equivalent to pushing the address at `fp + frameOffset` with
`push32` or `push64` (whichever has the pointer's width), then `store32_o offset`, or `store32` when
`offset` is 0. `store64_ind` is the same with `store64_o` or `store64`. The address is read at the
native pointer width, after the value was computed, and the offset is added as by
[`ptradd`](#ptradd). They are the store counterparts of [`load32_ind`/`load64_ind`](#loadind).

The compiler uses them for a 32-bit or 64-bit value written through a pointer parameter or local,
or through `this`: `p->x = e`, `*p = e` and `p[k] = e` with a constant `k`. A compound assignment
reads the value with `load32_ind`/`load64_ind` and writes it with `store32_ind`/`store64_ind`. The
frame offset and the value's offset must fit in 16 bits. Narrow values and structs keep the
separate instructions. The push and the store are never fused when a branch can target the store,
as in `(c ? p : q)->x = e`.

```
// struct S { int a; int b; long c; }; void F(S *p, int v) { p->b = v; }   (64-bit pointers)
     0: push32_p1
     1: store32_ind -8, 4
     6: return
```

---

<a id="storex"></a>
#### `storec_x`, `store32_x`, `store64_x`

Offset an address by a scaled `int` index, then store a value at the result.

| | |
|---|---|
| **Format** | `storec_x elementSize:short`, `store32_x elementSize:short`, `store64_x elementSize:short` |
| **Operands** | `elementSize`: the signed scale factor, normally the size of the array element. |
| **Stack** | `..., value, int, address → ...` |

`store32_x elementSize` is equivalent to `ptroffi elementSize; store32`, and likewise
`storec_x` for `storec` and `store64_x` for `store64`. The index is below the address, and it is
sign-extended as by [`ptroffi`](#ptroff). `storec_x` writes the low 8 bits of its `int` value.

The compiler uses them to write a `bool`, `char`, `uchar`, 32-bit or 64-bit array element, or the
member at offset 0 of a struct element, at an index computed at run time. They are the store
counterparts of [`loadc_x`, `load32_x` and `load64_x`](#loadx), with the same exceptions: a member
at a nonzero offset, a `long` index, a `uint` index on 64-bit pointers, and addresses that are
reused keep a separate `ptroffi` or `ptroffl`. When the address was just pushed from the frame, the
element is stored with [`storec_indx`, `store32_indx` or `store64_indx`](#storeindx) instead.

```
// void F(int i) { char[8] a = {}; a[i] = cast<char>(1); }
     0: lea_fp      0
     3: memzero     8
     6: consti_1
     7: push32_p0
     8: lea_fp      0
    11: storec_x    1
    14: return
```

---

<a id="storeindx"></a>
#### `storec_indx`, `store32_indx`, `store64_indx`

Store indirectly through an address held in the frame, at a scaled `int` index: read the address,
then store a value at the address plus the index times a scale.

| | |
|---|---|
| **Format** | `storec_indx frameOffset:short, elementSize:short`, and likewise `store32_indx` and `store64_indx` |
| **Operands** | `frameOffset`: signed 16-bit byte offset from `fp` of the address. `elementSize`: the signed scale factor, normally the size of the array element. |
| **Stack** | `..., value, int → ...` |

`store32_indx frameOffset, elementSize` is equivalent to pushing the address at `fp + frameOffset`
with `push32` or `push64` (whichever has the pointer's width), then `store32_x elementSize`.
`store64_indx` is the same with `store64_x`, and `storec_indx` with `storec_x`: it writes the low 8
bits of its `int` value, for a `bool`, `char` or `uchar` element. The address is read at the native
pointer width, after the value and the index were computed, and the index is sign-extended as by
[`ptroffi`](#ptroff). They are the store counterparts of
[`loadc_indx`, `load32_indx` and `load64_indx`](#loadindx), with the same exceptions.

```
// void F(int *a, int i, int v) { a[i] = v; }
     0: push32_p2
     1: push32_p1
     2: store32_indx -8, 4
     7: return
```

---

### 3.5 Pushing frame values

These instructions read a parameter or local directly from the frame and push it. They combine
[`lea_fp`](#lea_fp) and a [load](#load) into a single instruction. There are no far forms: a
variable whose offset doesn't fit in 16 bits is read with an [`ext`](#ext) `lea_fp` and a load.

<a id="push-narrow"></a>
#### `pushc`, `pushuc`, `pushs`, `pushus`

Push a narrow integer from the frame, widened to 32 bits.

| | |
|---|---|
| **Format** | `push<t> offset:short` |
| **Operands** | `offset`: signed byte offset from `fp`. |
| **Stack** | `... → ..., int` (`pushc`, `pushs`) · `... → ..., uint` (`pushuc`, `pushus`) |

| Opcode | Reads at `fp + offset` | Pushes |
|---|---|---|
| `pushc` | signed 8-bit value | `int`, sign-extended |
| `pushuc` | unsigned 8-bit value | `uint`, zero-extended |
| `pushs` | signed 16-bit value | `int`, sign-extended |
| `pushus` | unsigned 16-bit value | `uint`, zero-extended |

---

<a id="push32"></a>
#### `push32`, `push32_p0` … `push32_p3`, `push32_l0` … `push32_l3`

Push a 32-bit value from the frame.

| | |
|---|---|
| **Format** | `push32 offset:short` · `push32_p<n>` · `push32_l<n>` |
| **Operands** | `offset`: signed byte offset from `fp`. |
| **Stack** | `... → ..., value32` |

| Opcode | Reads the 32-bit value at |
|---|---|
| `push32` | `fp + offset` |
| `push32_p0` | `fp − 8` (parameter slot 0) |
| `push32_p1` | `fp − 16` (parameter slot 1) |
| `push32_p2` | `fp − 24` (parameter slot 2) |
| `push32_p3` | `fp − 32` (parameter slot 3) |
| `push32_l0` | `fp + 0` (local slot 0) |
| `push32_l1` | `fp + 8` (local slot 1) |
| `push32_l2` | `fp + 16` (local slot 2) |
| `push32_l3` | `fp + 24` (local slot 3) |

Used for `int`, `uint` and `float` variables, and for addresses when compiling for 32-bit
pointers.

---

<a id="push64"></a>
#### `push64`, `push64_p0` … `push64_p3`, `push64_l0` … `push64_l3`

Push a 64-bit value from the frame.

| | |
|---|---|
| **Format** | `push64 offset:short` · `push64_p<n>` · `push64_l<n>` |
| **Operands** | `offset`: signed byte offset from `fp`. |
| **Stack** | `... → ..., value64` |

| Opcode | Reads the 64-bit value at |
|---|---|
| `push64` | `fp + offset` |
| `push64_p0` | `fp − 8` (parameter slot 0) |
| `push64_p1` | `fp − 16` (parameter slot 1) |
| `push64_p2` | `fp − 24` (parameter slot 2) |
| `push64_p3` | `fp − 32` (parameter slot 3) |
| `push64_l0` | `fp + 0` (local slot 0) |
| `push64_l1` | `fp + 8` (local slot 1) |
| `push64_l2` | `fp + 16` (local slot 2) |
| `push64_l3` | `fp + 24` (local slot 3) |

Used for `long`, `ulong` and `double` variables, and for addresses when compiling for 64-bit
pointers.

---

### 3.6 Popping into the frame

<a id="pop"></a>
#### `pop`

Discard the top slot of the stack.

| | |
|---|---|
| **Format** | `pop` |
| **Stack** | `..., slot → ...` |

Used to discard the value of an expression statement.

---

<a id="pop-narrow"></a>
#### `popc`, `pops`

Pop an integer and store it, truncated, in the frame.

| | |
|---|---|
| **Format** | `popc offset:short` · `pops offset:short` |
| **Operands** | `offset`: signed byte offset from `fp`. |
| **Stack** | `..., int → ...` |

`popc` writes the low 8 bits of the value to `fp + offset`. `pops` writes the low 16 bits. They are
used for both signed and unsigned narrow types.

---

<a id="pop32"></a>
#### `pop32`, `pop32_l0` … `pop32_l3`

Pop a 32-bit value and store it in the frame.

| | |
|---|---|
| **Format** | `pop32 offset:short` · `pop32_l<n>` |
| **Operands** | `offset`: signed byte offset from `fp`. |
| **Stack** | `..., value32 → ...` |

| Opcode | Writes the 32-bit value to |
|---|---|
| `pop32` | `fp + offset` |
| `pop32_l0` | `fp + 0` (local slot 0) |
| `pop32_l1` | `fp + 8` (local slot 1) |
| `pop32_l2` | `fp + 16` (local slot 2) |
| `pop32_l3` | `fp + 24` (local slot 3) |

---

<a id="pop64"></a>
#### `pop64`, `pop64_l0` … `pop64_l3`

Pop a 64-bit value and store it in the frame.

| | |
|---|---|
| **Format** | `pop64 offset:short` · `pop64_l<n>` |
| **Operands** | `offset`: signed byte offset from `fp`. |
| **Stack** | `..., value64 → ...` |

| Opcode | Writes the 64-bit value to |
|---|---|
| `pop64` | `fp + offset` |
| `pop64_l0` | `fp + 0` (local slot 0) |
| `pop64_l1` | `fp + 8` (local slot 1) |
| `pop64_l2` | `fp + 16` (local slot 2) |
| `pop64_l3` | `fp + 24` (local slot 3) |

---

### 3.7 Block memory operations

<a id="memcopy"></a>
#### `memcopy`

Copy a block of memory.

| | |
|---|---|
| **Format** | `memcopy size:ushort` |
| **Operands** | `size`: the number of bytes to copy. A larger size is encoded with [`ext`](#ext). |
| **Stack** | `..., sourceAddress, destAddress → ...` |

Copies `size` bytes from `sourceAddress` to `destAddress`. The two blocks must not overlap. The
compiler uses it for struct assignment, struct initialization, and to copy a struct returned by a
function into its destination. Like the [stores](#34-stores-through-an-address), it takes the
destination on top, since the source of an assignment is evaluated before its target.

---

<a id="memzero"></a>
#### `memzero`

Zero a block of memory.

| | |
|---|---|
| **Format** | `memzero size:ushort` |
| **Operands** | `size`: the number of bytes to zero. A larger size is encoded with [`ext`](#ext). |
| **Stack** | `..., address → ...` |

Sets `size` bytes at `address` to 0. The compiler uses it for empty initializers (`= {}`) and to
zero the remainder of partially initialized arrays and structs.

---

### 3.8 Stack manipulation

These instructions move whole 8-byte slots, so they work on a value of any type that occupies a
single slot.

<a id="dup"></a>
#### `dup`

Duplicate the top slot.

| | |
|---|---|
| **Format** | `dup` |
| **Stack** | `..., a → ..., a, a` |

---

<a id="dupins"></a>
#### `dupins`

Duplicate the top slot and insert the copy below the second slot.

| | |
|---|---|
| **Format** | `dupins` |
| **Stack** | `..., a, b → ..., b, a, b` |

Used to keep a copy of the top slot below an address that is still needed. A compound assignment
or increment through an address on the stack uses it to leave its result below the address, as in
`x = p->n->b += v`, and, when its rhs is evaluated first, to keep a copy of the address below the
rhs. A struct assignment whose value is used keeps a copy of its destination address below the
source address that [`memcopy`](#memcopy) consumes.

---

<a id="swap"></a>
#### `swap`

Exchange the top two slots.

| | |
|---|---|
| **Format** | `swap` |
| **Stack** | `..., a, b → ..., b, a` |

---

### 3.9 Type conversions

<a id="conversions"></a>
#### `itoc` … `dtof`

Convert the value on top of the stack to another type, in place.

| | |
|---|---|
| **Format** | the mnemonic alone (no operands) |
| **Stack** | `..., value → ..., result` |

| Opcode | From | To | Conversion |
|---|---|---|---|
| `itoc` | `int` | `int` | Truncate to 8 bits, then sign-extend. |
| `uitouc` | `uint` | `uint` | Truncate to 8 bits, then zero-extend. |
| `itos` | `int` | `int` | Truncate to 16 bits, then sign-extend. |
| `uitous` | `uint` | `uint` | Truncate to 16 bits, then zero-extend. |
| `itol` | `int` | `long` | Sign-extend. |
| `uitoul` | `uint` | `ulong` | Zero-extend. |
| `itof` | `int` | `float` | Round to nearest representable value. |
| `uitof` | `uint` | `float` | Round to nearest representable value. |
| `itod` | `int` | `double` | Exact. |
| `uitod` | `uint` | `double` | Exact. |
| `ltoi` | `long` | `int` | Keep the low 32 bits. |
| `ltof` | `long` | `float` | Round to nearest representable value. |
| `ultof` | `ulong` | `float` | Round to nearest representable value. |
| `ltod` | `long` | `double` | Round to nearest representable value. |
| `ultod` | `ulong` | `double` | Round to nearest representable value. |
| `ftoi` | `float` | `int` | Truncate toward zero. |
| `ftoui` | `float` | `uint` | Truncate toward zero. |
| `ftol` | `float` | `long` | Truncate toward zero. |
| `ftoul` | `float` | `ulong` | Truncate toward zero. |
| `ftod` | `float` | `double` | Exact. |
| `dtoi` | `double` | `int` | Truncate toward zero. |
| `dtoui` | `double` | `uint` | Truncate toward zero. |
| `dtol` | `double` | `long` | Truncate toward zero. |
| `dtoul` | `double` | `ulong` | Truncate toward zero. |
| `dtof` | `double` | `float` | Round to nearest representable value. |

The conversions follow C++ `static_cast` semantics on the host. Converting a floating point value
that is out of range for the destination integer type (including NaN and infinities) is undefined.

Some conversions need no instruction:

- Between signed and unsigned types of the same width, because the bits are unchanged.
- From `long` or `ulong` to `uint`, which uses `ltoi`.
- From `long` to a narrow type, which uses `ltoi` followed by `itoc`, `uitouc`, `itos` or `uitous`.

---

### 3.10 Pointer arithmetic

<a id="ptradd"></a>
#### `ptradd`

Offset an address by a constant number of bytes.

| | |
|---|---|
| **Format** | `ptradd offset:short` |
| **Operands** | `offset`: the signed byte offset. |
| **Stack** | `..., address → ..., address` |

Computes `address + offset`, wrapping around like `addi` (32-bit pointers) or `addl` (64-bit
pointers). The compiler uses it for member accesses, constant subscripts and pointer increments.
When the offset doesn't fit in a `short`, the compiler pushes a constant and emits `addi`/`addl`
instead.

---

<a id="ptroff"></a>
#### `ptroffi`, `ptroffl`

Offset an address by a scaled integer.

| | |
|---|---|
| **Format** | `ptroffi elementSize:short` · `ptroffl elementSize:short` |
| **Operands** | `elementSize`: the signed scale factor, normally the size of the pointed-to type. It is negated to subtract an offset from a pointer. |
| **Stack** | `ptroffi`: `..., int, address → ..., address` · `ptroffl`: `..., long, address → ..., address` |

Computes `address + offset × elementSize`. The offset is below the address. `ptroffi` sign-extends
its `int` offset. The compiler widens `uint` offsets to `long` on 64-bit pointers and uses
`ptroffl` instead. When `elementSize` doesn't fit in a `short`, the compiler emits `muli`/`mull`
and `addi`/`addl` instead.

The address is on top so that the instruction that computes it comes right before the access,
which can absorb it. The compiler evaluates the offset first, then the address:
- for `p + n`, `n + p` and `p - n`, whose operands the language evaluates in an unspecified order;
- for `p += n` and `p -= n`, whose rhs the language evaluates first;
- for a subscript `E1[E2]`, which evaluates `E1` first, when that can't be observed: neither has
  side effects, or only `E2` does and `E1` is `this` or an array at a fixed address (a local, a
  global, or a member of `this`). Otherwise it evaluates `E1` first and puts it on top with a
  [`swap`](#swap).

A `ptroffi` directly followed by `loadc`, `load32` or `load64` is emitted as
[`loadc_x`, `load32_x` or `load64_x`](#loadx), and one directly followed by `storec`, `store32` or
`store64` as [`storec_x`, `store32_x` or `store64_x`](#storex). When the address was also just
pushed from the frame, the push, the `ptroffi` and the access become one
[`loadc_indx`, `load32_indx`, `load64_indx`](#loadindx), [`storec_indx`, `store32_indx` or
`store64_indx`](#storeindx).

---

<a id="ptrdiff"></a>
#### `ptrdiff`

Compute the number of elements between two addresses.

| | |
|---|---|
| **Format** | `ptrdiff elementSize:short` |
| **Operands** | `elementSize`: the size of the pointed-to type. |
| **Stack** | `..., address1, address2 → ..., int` (32-bit pointers) or `..., address1, address2 → ..., long` (64-bit pointers) |

Computes `(address1 − address2) / elementSize` as a pointer-sized signed integer, truncating toward
zero. The result is exact when both addresses point into the same array. When `elementSize` doesn't
fit in a `short`, the compiler emits `subi`/`subl` followed by `divi`/`divl` instead.

---

### 3.11 In-place increment

<a id="inci-incl"></a>
#### `inci`, `incl`

Add a small constant to a value in the frame, without touching the operand stack.

| | |
|---|---|
| **Format** | `inci offset:short, delta:char` · `incl offset:short, delta:char` |
| **Operands** | `offset`: the signed byte offset of the value from `fp`, as in [`push32`](#push32). Non-negative offsets are locals and negative offsets are parameters. `delta`: the signed amount to add. |
| **Stack** | `... → ...` |

`inci` adds the sign-extended `delta` to the 32-bit integer at `fp + offset`, and `incl` adds it to
the 64-bit integer there. Both wrap modulo 2³² or 2⁶⁴, and both write exactly 4 or 8 bytes.

The compiler uses these instructions for `++`, `--`, `+=`/`-=` by a constant and `x = x ± c`,
applied to a 32-bit or 64-bit integer (or, except for `x = x ± c`, a pointer) in the frame at an
offset that fits in a `short`: a variable, a member accessed with `.`, or an array element at a
constant index. The amount added (scaled by the element size for pointers) must fit in a
`char`. When the value of the expression is needed, the compiler pushes the value before (postfix)
or after (prefix) the increment:

```
// for (int i = 0; i < 10; ++i) ...    (i is the local at fp + 8)
    15: inci        8, 1

// ++p.mY, where p is a local struct { int mX; int mY; } at fp + 0
    20: inci        4, 1
```

---

<a id="inci-incl-ind"></a>
#### `inci_ind`, `incl_ind`

Add a small constant to a value at a constant byte offset from an address held in the frame,
without touching the operand stack.

| | |
|---|---|
| **Format** | `inci_ind frameOffset:short, offset:short, delta:char` · `incl_ind frameOffset:short, offset:short, delta:char` |
| **Operands** | `frameOffset`: signed 16-bit byte offset from `fp` of the address, as in [`load32_ind`](#loadind). `offset`: signed 16-bit byte offset from that address of the value. `delta`: the signed amount to add. |
| **Stack** | `... → ...` |

The address at `fp + frameOffset` is read at the native pointer width, and `offset` is added to it
as by [`ptradd`](#ptradd). `inci_ind` then adds the sign-extended `delta` to the 32-bit integer
at the resulting address, and `incl_ind` adds it to the 64-bit integer there. Both wrap modulo 2³²
or 2⁶⁴, and both write exactly 4 or 8 bytes. They are [`inci`/`incl`](#inci-incl) one level of
indirection further.

The compiler uses them for `++`, `--` and `+=`/`-=` by a constant applied to a 32-bit or 64-bit
integer or a pointer through a pointer parameter or local, or through `this`: `++p->x`, `--this->m`,
`p->x += c`, `++*p` and `p[k] -= c` with a constant `k`. The frame offset and the value's offset
must fit in a `short`, and the amount added (scaled by the element size for pointers) in a `char`.
They replace four instructions, such as `load32_ind -8, 4; constc 3; addi; store32_ind -8, 4`.
When the value of the expression is needed, the compiler loads it with
[`load32_ind`/`load64_ind`](#loadind) before (postfix) or after (prefix) the increment:

```
// counts[2] += 2, where counts is the int * parameter at fp - 16 (-p64)
     0: inci_ind    -16, 8, 2

// return p->c--, where p is the parameter at fp - 8 and c the long at offset 8
     0: load64_ind  -8, 8
     5: incl_ind    -8, 8, -1
    11: return64
```

---

### 3.12 Arithmetic

<a id="add-sub-mul"></a>
#### `addi`, `addl`, `addf`, `addd`, `subi`, `subl`, `subf`, `subd`, `muli`, `mull`, `mulf`, `muld`

Add, subtract or multiply the top two stack values.

| | |
|---|---|
| **Format** | the mnemonic alone (no operands) |
| **Stack** | `..., value1, value2 → ..., result` |

| Operation | `int` | `long` | `float` | `double` |
|---|---|---|---|---|
| `value1 + value2` | `addi` | `addl` | `addf` | `addd` |
| `value1 − value2` | `subi` | `subl` | `subf` | `subd` |
| `value1 × value2` | `muli` | `mull` | `mulf` | `muld` |

The integer forms wrap modulo 2³² or 2⁶⁴ on overflow. Because the resulting bits are the same, they
are also used for `uint` and `ulong`. The floating point forms follow IEEE 754.

---

<a id="div-rem"></a>
#### `divi`, `divui`, `divl`, `divul`, `divf`, `divd`, `remi`, `remui`, `reml`, `remul`

Divide the top two stack values, or compute the remainder.

| | |
|---|---|
| **Format** | the mnemonic alone (no operands) |
| **Stack** | `..., value1, value2 → ..., result` |

| Operation | `int` | `uint` | `long` | `ulong` | `float` | `double` |
|---|---|---|---|---|---|---|
| `value1 / value2` | `divi` | `divui` | `divl` | `divul` | `divf` | `divd` |
| `value1 % value2` | `remi` | `remui` | `reml` | `remul` | — | — |

Integer division truncates toward zero. The remainder has the sign of `value1`. Integer division
or remainder by zero is undefined, as is dividing the most negative signed value by −1. Floating
point division follows IEEE 754.

---

### 3.13 Shifts and bitwise logic

<a id="shifts"></a>
#### `lshi`, `lshl`, `rshi`, `rshui`, `rshl`, `rshul`

Shift `value1` by `value2` bits.

| | |
|---|---|
| **Format** | the mnemonic alone (no operands) |
| **Stack** | `..., value1, value2 → ..., result` |

| Opcode | Operand types | Operation |
|---|---|---|
| `lshi` | `int`, `int` | Shift left. Also used for `uint`. |
| `lshl` | `long`, `long` | Shift left. Also used for `ulong`. |
| `rshi` | `int`, `int` | Arithmetic shift right. The sign bit is replicated. |
| `rshui` | `uint`, `uint` | Logical shift right. Zeros are shifted in. |
| `rshl` | `long`, `long` | Arithmetic shift right. |
| `rshul` | `ulong`, `ulong` | Logical shift right. |

The shift count is the same width as the value being shifted. A count that is negative, or greater
than or equal to the bit width, is undefined.

---

<a id="bitwise"></a>
#### `andi`, `andl`, `ori`, `orl`, `xori`, `xorl`

Bitwise logic on the top two stack values.

| | |
|---|---|
| **Format** | the mnemonic alone (no operands) |
| **Stack** | `..., value1, value2 → ..., result` |

| Operation | 32-bit | 64-bit |
|---|---|---|
| `value1 & value2` | `andi` | `andl` |
| `value1 \| value2` | `ori` | `orl` |
| `value1 ^ value2` | `xori` | `xorl` |

The same opcodes serve signed and unsigned types. There is no complement instruction. The compiler
implements `~x` as `consti_n1` followed by `xori` (or `constl_n1` and `xorl`).

---

### 3.14 Negation and logical not

<a id="neg"></a>
#### `negi`, `negl`, `negf`, `negd`

Negate the value on top of the stack.

| | |
|---|---|
| **Format** | the mnemonic alone (no operands) |
| **Stack** | `..., value → ..., result` |

| Opcode | Type |
|---|---|
| `negi` | `int` |
| `negl` | `long` |
| `negf` | `float` |
| `negd` | `double` |

Integer negation wraps, so negating the most negative value yields the same value. Floating point
negation flips the sign bit, including for zeros and NaN.

---

<a id="not"></a>
#### `not`

Logical not.

| | |
|---|---|
| **Format** | `not` |
| **Stack** | `..., int → ..., int` |

Replaces the value with 1 if it is 0, and with 0 otherwise. It is a logical not (`!`), not a
bitwise complement. The compiler often folds `!` into the choice of branch instruction instead of
emitting `not`.

---

### 3.15 Comparisons

<a id="cmp"></a>
#### `cmpeq*`, `cmpne*`, `cmplt*`, `cmple*`, `cmpgt*`, `cmpge*`

Compare the top two stack values.

| | |
|---|---|
| **Format** | the mnemonic alone (no operands) |
| **Stack** | `..., value1, value2 → ..., int` |

Pushes 1 if `value1 <op> value2` holds, and 0 otherwise.

| Comparison | `int` | `uint` | `long` | `ulong` | `float` | `double` |
|---|---|---|---|---|---|---|
| `value1 == value2` | `cmpeqi` | `cmpeqi` | `cmpeql` | `cmpeql` | `cmpeqf` | `cmpeqd` |
| `value1 != value2` | `cmpnei` | `cmpnei` | `cmpnel` | `cmpnel` | `cmpnef` | `cmpned` |
| `value1 < value2` | `cmplti` | `cmpltui` | `cmpltl` | `cmpltul` | `cmpltf` | `cmpltd` |
| `value1 <= value2` | `cmplei` | `cmpleui` | `cmplel` | `cmpleul` | `cmplef` | `cmpled` |
| `value1 > value2` | `cmpgti` | `cmpgtui` | `cmpgtl` | `cmpgtul` | `cmpgtf` | `cmpgtd` |
| `value1 >= value2` | `cmpgei` | `cmpgeui` | `cmpgel` | `cmpgeul` | `cmpgef` | `cmpged` |

Equality doesn't depend on signedness, so there are no unsigned equality opcodes. Floating point
comparisons follow IEEE 754. If either operand is NaN, every comparison yields 0 except
`cmpnef`/`cmpned`, which yield 1.

---

<a id="tstl"></a>
#### `tstl`

Test a 64-bit value against zero.

| | |
|---|---|
| **Format** | the mnemonic alone (no operands) |
| **Stack** | `..., value64 → ..., int` |

Replaces the value with 1 if it is non-zero, and with 0 otherwise. It is equivalent to
`constl_0; cmpnel`. The compiler uses it for a long, ulong or 64-bit pointer compared with zero
when the result is used as a value, for example `return p != null;`. As the condition of a branch,
the same comparison compiles to [`ifzl`/`ifnzl`](#ifzl-ifnzl) instead.

```
// bool H(int *p) { return p != null; }   (64-bit pointers)
     0: push64_p0
     1: tstl
     2: return32
```

---

### 3.16 Conditional branches

All branch offsets are relative to the address immediately following the instruction's operand. In
`bondd` output, the offset is followed by the absolute target in parentheses, e.g. `brz 3 (9)`. A
branch whose offset doesn't fit in 16 bits is executed by [`ext`](#ext).

<a id="ifzi-ifnzi"></a>
#### `ifzi`, `ifnzi`

Pop an int condition and branch on it.

| | |
|---|---|
| **Format** | `ifzi offset:off16` · `ifnzi offset:off16` |
| **Operands** | `offset`: the branch offset. |
| **Stack** | `..., int → ...` |

Pops the condition. `ifzi` branches if it is zero, and `ifnzi` branches if it is non-zero. Otherwise execution continues with the next instruction. These are the branches used by
`if`, `while` and `for` statements, except where a condition is a signed int comparison (see
[`ifeqi` … `iflei`](#ifeqi-iflei)) or a 64-bit value compared with zero (see
[`ifzl`/`ifnzl`](#ifzl-ifnzl)).

---

<a id="ifzl-ifnzl"></a>
#### `ifzl`, `ifnzl`

Pop a 64-bit condition and branch on it.

| | |
|---|---|
| **Format** | `ifzl offset:off16` · `ifnzl offset:off16` |
| **Operands** | `offset`: the branch offset. |
| **Stack** | `..., value64 → ...` |

Pops the condition. `ifzl` branches if all 64 bits are zero, and `ifnzl` branches otherwise. The compiler emits them for conditions that compare a long, ulong or 64-bit
pointer with zero, including operands of `!`, `&&` and `||` in a condition. The value itself is
tested, so `p != null` costs no comparison:

```
// int F(int *p) { if (p != null) { return *p; } return 0; }   (64-bit pointers)
     0: push64_p0
     1: ifzl        3 (7)      // skip the then-branch if p is null
     4: push64_p0
     5: load32
     6: return32
     7: consti_0
     8: return32
```

---

<a id="ifeqi-iflei"></a>
#### `ifeqi`, `ifnei`, `iflti`, `ifgei`, `ifgti`, `iflei`

Compare two ints and branch on the result.

| | |
|---|---|
| **Format** | `ifeqi offset:off16`, and likewise for `ifnei`, `iflti`, `ifgei`, `ifgti` and `iflei` |
| **Operands** | `offset`: the branch offset. |
| **Stack** | `..., int a, int b → ...` |

Pops `b` and `a`, then branches if `a == b` (`ifeqi`), `a != b` (`ifnei`), `a < b` (`iflti`),
`a >= b` (`ifgei`), `a > b` (`ifgti`) or `a <= b` (`iflei`). Otherwise execution continues with the
next instruction. The relational forms compare signed values. `ifeqi` and `ifnei` don't depend on
signedness, so they also serve `uint`, `bool` and 32-bit pointer equality.

Each one does the work of a `cmp*i` followed by `ifnzi`. Since `!(a < b)` is exactly `a >= b` for
ints, `cmp*i` followed by `ifzi` maps to the inverse relation:

```
// if (n < 2) return n;
     0: push32_p0
     1: consti_2
     2: ifgei       2 (7)      // skip the then-branch if n >= 2
     5: push32_p0
     6: return32
```

The compiler emits them for conditions of `if`, `while`, `for`, `do` and `?:`, including operands of
`!`, `&&` and `||` in those conditions.

---

<a id="brz-brnz"></a>
#### `brz`, `brnz`

Branch on a condition, keeping it on the stack if the branch is taken.

| | |
|---|---|
| **Format** | `brz offset:off16` · `brnz offset:off16` |
| **Operands** | `offset`: the branch offset. |
| **Stack** | branch taken: `..., int → ..., int` · not taken: `..., int → ...` |

`brz` branches if the condition is zero. `brnz` branches if it is non-zero. When
the branch is taken, the condition is left on the stack. When execution falls through, it is
popped.

These instructions implement the short-circuit operators. For `a && b`, if `a` is zero the result
is already on the stack and the branch skips the evaluation of `b`. Otherwise `a` is discarded and
`b` becomes the result:

```
// return (a > 0) && (b > 0);
     0: push32_p0
     1: consti_0
     2: cmpgti
     3: brz         3 (9)      // if a > 0 is false, leave 0 on the stack and jump
     6: push32_p1
     7: consti_0
     8: cmpgti
     9: return32
```

---

<a id="nbrz-nbrnz"></a>
#### `nbrz`, `nbrnz`

Negate a condition, then branch on it, keeping it on the stack if the branch is taken.

| | |
|---|---|
| **Format** | `nbrz offset:off16` · `nbrnz offset:off16` |
| **Operands** | `offset`: the branch offset. |
| **Stack** | branch taken: `..., int → ..., int` · not taken: `..., int → ...` |

First replaces the condition `c` with its logical negation (1 if `c` is 0, and 0 otherwise). Then
behaves exactly like [`brz`/`brnz`](#brz-brnz) on the negated value. So `nbrz` branches when the
original condition is non-zero, leaving 0 on the stack, and `nbrnz` branches when it is zero,
leaving 1. The compiler uses these for short-circuit operators whose operand is negated with `!`.

> When a branch targets another branch, the code generator threads the jump straight to the final
> destination and may rewrite the opcode (for example a `brz` into an `nbrnz` or an `ifzi`) so that
> the stack effect is preserved.

---

### 3.17 Unconditional branches

<a id="goto"></a>
#### `goto`

Branch unconditionally.

| | |
|---|---|
| **Format** | `goto offset:off16` |
| **Operands** | `offset`: the branch offset. |
| **Stack** | `... → ...` |

---

### 3.18 Switches

Both switch instructions pop an `int` key and branch to the matching case. Their operand is an
inline jump table. It starts at the next 4-byte boundary in the function's code (counting from the
start of the function's code), so 0 to 3 padding bytes follow the opcode. All values in the table
are 32-bit integers, and **all offsets are relative to the end of the jump table**.

The compiler chooses `tableswitch` when the case values are dense, and `lookupswitch` otherwise.

<a id="lookupswitch"></a>
#### `lookupswitch`

Branch to the offset matching a key, by searching a sorted table.

| | |
|---|---|
| **Format** | `lookupswitch <padding> defaultOffset numMatches (match offset)…` |
| **Operands** | see the table layout below |
| **Stack** | `..., int → ...` |

| Field | Type | Meaning |
|---|---|---|
| padding | 0–3 bytes | Aligns the table to 4 bytes. |
| `defaultOffset` | `int32` | Offset taken when no match is found. |
| `numMatches` | `uint32` | Number of match/offset pairs. |
| `match[i]`, `offset[i]` | `int32`, `int32` | `numMatches` pairs, sorted by ascending `match`. |

The VM searches the pairs with a binary search. The table occupies `(2 + 2 × numMatches) × 4`
bytes after the padding.

```
     0: push32_p0
     1: lookupswitch
         default: 6 (34)
               1: 0 (28)
             100: 3 (31)
    28: constc      10
    ...
```

---

<a id="tableswitch"></a>
#### `tableswitch`

Branch to the offset matching a key, by indexing a table.

| | |
|---|---|
| **Format** | `tableswitch <padding> defaultOffset minMatch maxMatch offset…` |
| **Operands** | see the table layout below |
| **Stack** | `..., int → ...` |

| Field | Type | Meaning |
|---|---|---|
| padding | 0–3 bytes | Aligns the table to 4 bytes. |
| `defaultOffset` | `int32` | Offset taken when the key is outside `[minMatch, maxMatch]`. |
| `minMatch` | `int32` | Smallest key in the table. |
| `maxMatch` | `int32` | Largest key in the table. Must be ≥ `minMatch`. |
| `offset[i]` | `int32` | `maxMatch − minMatch + 1` offsets. `offset[key − minMatch]` is the target for `key`. |

Values in the range that have no case label get `defaultOffset`. The table occupies
`(4 + maxMatch − minMatch) × 4` bytes after the padding.

```
     0: push32_p0
     1: tableswitch
         default: 9 (37)
               1: 0 (28)
               2: 3 (31)
               3: 6 (34)
    28: constc      10
    ...
```

---

### 3.19 Function invocation

<a id="invoke"></a>
#### `invoke`

Call a function.

| | |
|---|---|
| **Format** | `invoke function:name index` |
| **Operands** | `function`: the function to call. In the CBO file it is an index into the qualified name table. The loader replaces it with the index of the function in the `CodeSegment`. |
| **Stack** | scalar return: `..., arguments → ..., value` · `void` return: `..., arguments → ...` · struct return: `..., arguments, returnAddress → ...` |

**Calling sequence.** Before `invoke`, the caller pushes, in order:

1. The arguments, **last argument first**, so that argument 0 ends up on top. Each argument
   occupies `ceil(size / 8)` slots. Struct arguments are pushed with [`loadmem`](#loadmem).
2. For a member function, the `this` pointer.
3. For a function that returns a struct, the address of a caller-allocated buffer for the return
   value, usually obtained with [`lea_fp`](#lea_fp).

The callee's frame pointer is placed directly above the arguments, so they become its parameters
in place: argument 0 at `fp − 8`, and so on (`this` at `fp − 8` and argument 0 at `fp − 16` for a
member function). See [Stack frames](#stack-frames).

**Return value.** On return, the arguments, the `this` pointer and the return buffer address are
removed from the stack. A function that returns a scalar leaves its result in a single slot, where
the deepest argument was. A `void` function or a function that returns a struct leaves nothing; a
struct result is in the return buffer.

The callee may be a Bond function or a native function bound to the VM. The calling sequence is
the same.

```
// int CallAdd3() { return Add3(1, 2, 3); }
     0: constc      3
     2: consti_2
     3: consti_1
     4: invoke      Add3       // pops 3 slots, pushes the int result
     7: return32

// int CallBig() { Big b = {}; b = MakeBig(5); return b.x[0]; }   (Big is 24 bytes)
     0: lea_fp      0
     3: memzero     24         // b = {}
     6: constc      5          // argument 0
     8: lea_fp      24         // return buffer: a temporary local
    11: invoke      MakeBig    // pops the argument and the buffer address
    14: lea_fp      24         // source: the temporary
    17: lea_fp      0          // destination: local b
    20: memcopy     24         // b = temporary
    23: push32_l0
    24: return32
```

A local struct initialized by a call, as in `Big b = MakeBig(5);`, passes the address of the local
itself as the return buffer, so no copy is needed.

> **Note:** The stack delta recorded for `invoke` in `opcodes.h` is 0. The code generator accounts
> for the arguments and return value separately.

---

<a id="invokealign"></a>
#### `invokealign`

Call a function whose frame pointer requires more than slot alignment.

| | |
|---|---|
| **Format** | `invokealign function:name index` |
| **Operands** | `function`: the index of the function in the `CodeSegment`. |
| **Stack** | same as [`invoke`](#invoke) |

The compiler never emits this opcode, and it never appears in a CBO file. When the `CboLoader`
resolves an `invoke`, it substitutes `invokealign` if the callee's frame pointer alignment exceeds
`BOND_SLOT_SIZE`, because of an over-aligned parameter or local. In that case the packed arguments
on the caller's stack aren't where the callee's frame expects them. Before executing the callee,
`invokealign` moves the arguments up the stack to the aligned frame. If the callee's parameters
have no padding between them, the arguments keep their packed layout and move as one block.
Otherwise each argument moves to its frame pointer offset, as recorded in the callee's parameter
signatures. Apart from that, it behaves exactly like `invoke`.

---

### 3.20 Function return

All return instructions end the current function and resume the caller after its `invoke`. Values
remaining on the callee's operand stack are discarded.

<a id="return"></a>
#### `return`

Return from a `void` function.

| | |
|---|---|
| **Format** | `return` |
| **Stack** | `... → (discarded)` |

---

<a id="return32-return64"></a>
#### `return32`, `return64`

Return a scalar value.

| | |
|---|---|
| **Format** | `return32` · `return64` |
| **Stack** | `..., value32 → (discarded)` · `..., value64 → (discarded)` |

Copies the 32-bit or 64-bit value on top of the stack to the caller's return slot. `return32` is
used for `bool`, `char`, `short`, `int` and `float` results (and their unsigned counterparts), and
for addresses with 32-bit pointers. `return64` is used for `long`, `ulong` and `double` results, and
for addresses with 64-bit pointers.

---

<a id="returnmem"></a>
#### `returnmem`

Return a struct value.

| | |
|---|---|
| **Format** | `returnmem size:ushort` |
| **Operands** | `size`: the size of the struct in bytes. A larger size is encoded with [`ext`](#ext). |
| **Stack** | `..., address → (discarded)` |

Copies `size` bytes from `address` to the return buffer supplied by the caller (see
[`invoke`](#invoke)).

```
// Big MakeBig(int v) { Big b = {}; b.x[0] = v; return b; }
     0: lea_fp      0
     3: memzero     24
     6: push32_p0
     7: pop32_l0
     8: lea_fp      0
    11: returnmem   24
```

---

### 3.21 Extended instructions

<a id="ext"></a>
#### `ext`

Execute an entry of the function's extended instruction table.

| | |
|---|---|
| **Format** | `ext index:ext index` |
| **Operands** | `index`: index into the function's extended instruction table. |
| **Stack** | that of the entry's instruction |

Each function has its own extended instruction table, stored after its code in the CBO file (see
[`cbo-file-format.md`](cbo-file-format.md#func-blob-func)). An entry holds a 16-bit opcode and a
signed 32-bit operand. `ext` executes the entry's instruction with that operand in place of the
instruction's normal 16-bit operand. It is how the compiler encodes an operand that doesn't fit in
16 bits, without a separate wide opcode for each instruction:

- A **branch** ([`ifzi`](#ifzi-ifnzi) … [`iflei`](#ifeqi-iflei), [`brz`](#brz-brnz) …
  [`nbrnz`](#nbrz-nbrnz) and [`goto`](#goto)) whose target is more than 32 KB away. The offset is
  relative to the end of the `ext` instruction, exactly as for the short branch, which `ext`
  replaces byte for byte.
- [`lea_fp`](#lea_fp) with a frame offset outside the 16-bit range.
- [`loadmem`](#loadmem), [`memcopy`](#memcopy), [`memzero`](#memzero) and
  [`returnmem`](#returnmem) with a size over 65535 bytes. The operand is the size, read as an
  unsigned 32-bit value.

No other opcodes are valid in an entry. Opcode values of 256 and above are reserved for a secondary
opcode space for rarely executed instructions. None is defined yet, so the `CboValidator` rejects
them, as it rejects an index beyond the end of the table and a branch target outside the
function's code. Entries are deduplicated within a function, so several `ext` instructions can
share one.

```
// int F(int a) { char[40000] pad = {}; int x = a; return x; }
     ...
     6: push32_p0
     7: ext         lea_fp 40000   // push fp + 40000, the address of x
    10: store32
```

`ext` costs more than the instruction it executes: the VM reads the table entry and dispatches on
it a second time, out of line. The compiler emits it only where the short form can't be used.

---

## 4. Appendix: opcode table

Opcode values are assigned in the order of `BOND_OPCODE_LIST`, starting from 0. The length includes
the opcode byte. The stack delta is the nominal value recorded in `opcodes.h`. For the branches that
keep their condition when taken, and for `loadmem`, `invoke` and `ext`, the actual effect is
described in the instruction's entry. Values 228 to 255 are unassigned.

| Dec | Hex | Mnemonic | Operand | Length (bytes) | Stack delta (slots) |
|---:|---:|---|---|---:|---:|
| 0 | 0x00 | `nop` | — | 1 | 0 |
| 1 | 0x01 | `constc` | char | 2 | +1 |
| 2 | 0x02 | `constuc` | uchar | 2 | +1 |
| 3 | 0x03 | `consts` | short | 3 | +1 |
| 4 | 0x04 | `constus` | ushort | 3 | +1 |
| 5 | 0x05 | `const32` | value32 index | 3 | +1 |
| 6 | 0x06 | `const64` | value64 index | 3 | +1 |
| 7 | 0x07 | `consti_n1` | — | 1 | +1 |
| 8 | 0x08 | `consti_0` | — | 1 | +1 |
| 9 | 0x09 | `consti_1` | — | 1 | +1 |
| 10 | 0x0A | `consti_2` | — | 1 | +1 |
| 11 | 0x0B | `consti_4` | — | 1 | +1 |
| 12 | 0x0C | `consti_8` | — | 1 | +1 |
| 13 | 0x0D | `constl_n1` | — | 1 | +1 |
| 14 | 0x0E | `constl_0` | — | 1 | +1 |
| 15 | 0x0F | `constl_1` | — | 1 | +1 |
| 16 | 0x10 | `constl_2` | — | 1 | +1 |
| 17 | 0x11 | `constl_4` | — | 1 | +1 |
| 18 | 0x12 | `constl_8` | — | 1 | +1 |
| 19 | 0x13 | `constf_0` | — | 1 | +1 |
| 20 | 0x14 | `constf_1` | — | 1 | +1 |
| 21 | 0x15 | `constf_2` | — | 1 | +1 |
| 22 | 0x16 | `constd_0` | — | 1 | +1 |
| 23 | 0x17 | `constd_1` | — | 1 | +1 |
| 24 | 0x18 | `constd_2` | — | 1 | +1 |
| 25 | 0x19 | `lea_fp` | short | 3 | +1 |
| 26 | 0x1A | `lea_g` | name index | 3 | +1 |
| 27 | 0x1B | `lea_str` | string index | 3 | +1 |
| 28 | 0x1C | `loadc` | — | 1 | 0 |
| 29 | 0x1D | `loaduc` | — | 1 | 0 |
| 30 | 0x1E | `loads` | — | 1 | 0 |
| 31 | 0x1F | `loadus` | — | 1 | 0 |
| 32 | 0x20 | `load32` | — | 1 | 0 |
| 33 | 0x21 | `load64` | — | 1 | 0 |
| 34 | 0x22 | `load32_o` | short | 3 | 0 |
| 35 | 0x23 | `load64_o` | short | 3 | 0 |
| 36 | 0x24 | `load32_ind` | short, short | 5 | +1 |
| 37 | 0x25 | `load64_ind` | short, short | 5 | +1 |
| 38 | 0x26 | `loadc_x` | short | 3 | −1 |
| 39 | 0x27 | `load32_x` | short | 3 | −1 |
| 40 | 0x28 | `load64_x` | short | 3 | −1 |
| 41 | 0x29 | `loadc_indx` | short, short | 5 | 0 |
| 42 | 0x2A | `load32_indx` | short, short | 5 | 0 |
| 43 | 0x2B | `load64_indx` | short, short | 5 | 0 |
| 44 | 0x2C | `loadmem` | ushort | 3 | 0 |
| 45 | 0x2D | `storec` | — | 1 | −2 |
| 46 | 0x2E | `stores` | — | 1 | −2 |
| 47 | 0x2F | `store32` | — | 1 | −2 |
| 48 | 0x30 | `store64` | — | 1 | −2 |
| 49 | 0x31 | `store32_o` | short | 3 | −2 |
| 50 | 0x32 | `store64_o` | short | 3 | −2 |
| 51 | 0x33 | `store32_ind` | short, short | 5 | −1 |
| 52 | 0x34 | `store64_ind` | short, short | 5 | −1 |
| 53 | 0x35 | `storec_x` | short | 3 | −3 |
| 54 | 0x36 | `store32_x` | short | 3 | −3 |
| 55 | 0x37 | `store64_x` | short | 3 | −3 |
| 56 | 0x38 | `storec_indx` | short, short | 5 | −2 |
| 57 | 0x39 | `store32_indx` | short, short | 5 | −2 |
| 58 | 0x3A | `store64_indx` | short, short | 5 | −2 |
| 59 | 0x3B | `pushc` | short | 3 | +1 |
| 60 | 0x3C | `pushuc` | short | 3 | +1 |
| 61 | 0x3D | `pushs` | short | 3 | +1 |
| 62 | 0x3E | `pushus` | short | 3 | +1 |
| 63 | 0x3F | `push32` | short | 3 | +1 |
| 64 | 0x40 | `push32_p0` | — | 1 | +1 |
| 65 | 0x41 | `push32_p1` | — | 1 | +1 |
| 66 | 0x42 | `push32_p2` | — | 1 | +1 |
| 67 | 0x43 | `push32_p3` | — | 1 | +1 |
| 68 | 0x44 | `push32_l0` | — | 1 | +1 |
| 69 | 0x45 | `push32_l1` | — | 1 | +1 |
| 70 | 0x46 | `push32_l2` | — | 1 | +1 |
| 71 | 0x47 | `push32_l3` | — | 1 | +1 |
| 72 | 0x48 | `push64` | short | 3 | +1 |
| 73 | 0x49 | `push64_p0` | — | 1 | +1 |
| 74 | 0x4A | `push64_p1` | — | 1 | +1 |
| 75 | 0x4B | `push64_p2` | — | 1 | +1 |
| 76 | 0x4C | `push64_p3` | — | 1 | +1 |
| 77 | 0x4D | `push64_l0` | — | 1 | +1 |
| 78 | 0x4E | `push64_l1` | — | 1 | +1 |
| 79 | 0x4F | `push64_l2` | — | 1 | +1 |
| 80 | 0x50 | `push64_l3` | — | 1 | +1 |
| 81 | 0x51 | `pop` | — | 1 | −1 |
| 82 | 0x52 | `popc` | short | 3 | −1 |
| 83 | 0x53 | `pops` | short | 3 | −1 |
| 84 | 0x54 | `pop32` | short | 3 | −1 |
| 85 | 0x55 | `pop32_l0` | — | 1 | −1 |
| 86 | 0x56 | `pop32_l1` | — | 1 | −1 |
| 87 | 0x57 | `pop32_l2` | — | 1 | −1 |
| 88 | 0x58 | `pop32_l3` | — | 1 | −1 |
| 89 | 0x59 | `pop64` | short | 3 | −1 |
| 90 | 0x5A | `pop64_l0` | — | 1 | −1 |
| 91 | 0x5B | `pop64_l1` | — | 1 | −1 |
| 92 | 0x5C | `pop64_l2` | — | 1 | −1 |
| 93 | 0x5D | `pop64_l3` | — | 1 | −1 |
| 94 | 0x5E | `memcopy` | ushort | 3 | −2 |
| 95 | 0x5F | `memzero` | ushort | 3 | −1 |
| 96 | 0x60 | `dup` | — | 1 | +1 |
| 97 | 0x61 | `dupins` | — | 1 | +1 |
| 98 | 0x62 | `swap` | — | 1 | 0 |
| 99 | 0x63 | `itoc` | — | 1 | 0 |
| 100 | 0x64 | `uitouc` | — | 1 | 0 |
| 101 | 0x65 | `itos` | — | 1 | 0 |
| 102 | 0x66 | `uitous` | — | 1 | 0 |
| 103 | 0x67 | `itol` | — | 1 | 0 |
| 104 | 0x68 | `uitoul` | — | 1 | 0 |
| 105 | 0x69 | `itof` | — | 1 | 0 |
| 106 | 0x6A | `uitof` | — | 1 | 0 |
| 107 | 0x6B | `itod` | — | 1 | 0 |
| 108 | 0x6C | `uitod` | — | 1 | 0 |
| 109 | 0x6D | `ltoi` | — | 1 | 0 |
| 110 | 0x6E | `ltof` | — | 1 | 0 |
| 111 | 0x6F | `ultof` | — | 1 | 0 |
| 112 | 0x70 | `ltod` | — | 1 | 0 |
| 113 | 0x71 | `ultod` | — | 1 | 0 |
| 114 | 0x72 | `ftoi` | — | 1 | 0 |
| 115 | 0x73 | `ftoui` | — | 1 | 0 |
| 116 | 0x74 | `ftol` | — | 1 | 0 |
| 117 | 0x75 | `ftoul` | — | 1 | 0 |
| 118 | 0x76 | `ftod` | — | 1 | 0 |
| 119 | 0x77 | `dtoi` | — | 1 | 0 |
| 120 | 0x78 | `dtoui` | — | 1 | 0 |
| 121 | 0x79 | `dtol` | — | 1 | 0 |
| 122 | 0x7A | `dtoul` | — | 1 | 0 |
| 123 | 0x7B | `dtof` | — | 1 | 0 |
| 124 | 0x7C | `ptradd` | short | 3 | 0 |
| 125 | 0x7D | `ptroffi` | short | 3 | −1 |
| 126 | 0x7E | `ptroffl` | short | 3 | −1 |
| 127 | 0x7F | `ptrdiff` | short | 3 | −1 |
| 128 | 0x80 | `inci` | short, char | 4 | 0 |
| 129 | 0x81 | `incl` | short, char | 4 | 0 |
| 130 | 0x82 | `inci_ind` | short, short, char | 6 | 0 |
| 131 | 0x83 | `incl_ind` | short, short, char | 6 | 0 |
| 132 | 0x84 | `addi` | — | 1 | −1 |
| 133 | 0x85 | `addl` | — | 1 | −1 |
| 134 | 0x86 | `addf` | — | 1 | −1 |
| 135 | 0x87 | `addd` | — | 1 | −1 |
| 136 | 0x88 | `subi` | — | 1 | −1 |
| 137 | 0x89 | `subl` | — | 1 | −1 |
| 138 | 0x8A | `subf` | — | 1 | −1 |
| 139 | 0x8B | `subd` | — | 1 | −1 |
| 140 | 0x8C | `muli` | — | 1 | −1 |
| 141 | 0x8D | `mull` | — | 1 | −1 |
| 142 | 0x8E | `mulf` | — | 1 | −1 |
| 143 | 0x8F | `muld` | — | 1 | −1 |
| 144 | 0x90 | `divi` | — | 1 | −1 |
| 145 | 0x91 | `divui` | — | 1 | −1 |
| 146 | 0x92 | `divl` | — | 1 | −1 |
| 147 | 0x93 | `divul` | — | 1 | −1 |
| 148 | 0x94 | `divf` | — | 1 | −1 |
| 149 | 0x95 | `divd` | — | 1 | −1 |
| 150 | 0x96 | `remi` | — | 1 | −1 |
| 151 | 0x97 | `remui` | — | 1 | −1 |
| 152 | 0x98 | `reml` | — | 1 | −1 |
| 153 | 0x99 | `remul` | — | 1 | −1 |
| 154 | 0x9A | `lshi` | — | 1 | −1 |
| 155 | 0x9B | `lshl` | — | 1 | −1 |
| 156 | 0x9C | `rshi` | — | 1 | −1 |
| 157 | 0x9D | `rshui` | — | 1 | −1 |
| 158 | 0x9E | `rshl` | — | 1 | −1 |
| 159 | 0x9F | `rshul` | — | 1 | −1 |
| 160 | 0xA0 | `andi` | — | 1 | −1 |
| 161 | 0xA1 | `andl` | — | 1 | −1 |
| 162 | 0xA2 | `ori` | — | 1 | −1 |
| 163 | 0xA3 | `orl` | — | 1 | −1 |
| 164 | 0xA4 | `xori` | — | 1 | −1 |
| 165 | 0xA5 | `xorl` | — | 1 | −1 |
| 166 | 0xA6 | `negi` | — | 1 | 0 |
| 167 | 0xA7 | `negl` | — | 1 | 0 |
| 168 | 0xA8 | `negf` | — | 1 | 0 |
| 169 | 0xA9 | `negd` | — | 1 | 0 |
| 170 | 0xAA | `not` | — | 1 | 0 |
| 171 | 0xAB | `tstl` | — | 1 | 0 |
| 172 | 0xAC | `cmpeqi` | — | 1 | −1 |
| 173 | 0xAD | `cmpeql` | — | 1 | −1 |
| 174 | 0xAE | `cmpeqf` | — | 1 | −1 |
| 175 | 0xAF | `cmpeqd` | — | 1 | −1 |
| 176 | 0xB0 | `cmpnei` | — | 1 | −1 |
| 177 | 0xB1 | `cmpnel` | — | 1 | −1 |
| 178 | 0xB2 | `cmpnef` | — | 1 | −1 |
| 179 | 0xB3 | `cmpned` | — | 1 | −1 |
| 180 | 0xB4 | `cmplti` | — | 1 | −1 |
| 181 | 0xB5 | `cmpltui` | — | 1 | −1 |
| 182 | 0xB6 | `cmpltl` | — | 1 | −1 |
| 183 | 0xB7 | `cmpltul` | — | 1 | −1 |
| 184 | 0xB8 | `cmpltf` | — | 1 | −1 |
| 185 | 0xB9 | `cmpltd` | — | 1 | −1 |
| 186 | 0xBA | `cmplei` | — | 1 | −1 |
| 187 | 0xBB | `cmpleui` | — | 1 | −1 |
| 188 | 0xBC | `cmplel` | — | 1 | −1 |
| 189 | 0xBD | `cmpleul` | — | 1 | −1 |
| 190 | 0xBE | `cmplef` | — | 1 | −1 |
| 191 | 0xBF | `cmpled` | — | 1 | −1 |
| 192 | 0xC0 | `cmpgti` | — | 1 | −1 |
| 193 | 0xC1 | `cmpgtui` | — | 1 | −1 |
| 194 | 0xC2 | `cmpgtl` | — | 1 | −1 |
| 195 | 0xC3 | `cmpgtul` | — | 1 | −1 |
| 196 | 0xC4 | `cmpgtf` | — | 1 | −1 |
| 197 | 0xC5 | `cmpgtd` | — | 1 | −1 |
| 198 | 0xC6 | `cmpgei` | — | 1 | −1 |
| 199 | 0xC7 | `cmpgeui` | — | 1 | −1 |
| 200 | 0xC8 | `cmpgel` | — | 1 | −1 |
| 201 | 0xC9 | `cmpgeul` | — | 1 | −1 |
| 202 | 0xCA | `cmpgef` | — | 1 | −1 |
| 203 | 0xCB | `cmpged` | — | 1 | −1 |
| 204 | 0xCC | `brz` | off16 | 3 | −1 |
| 205 | 0xCD | `brnz` | off16 | 3 | −1 |
| 206 | 0xCE | `nbrz` | off16 | 3 | −1 |
| 207 | 0xCF | `nbrnz` | off16 | 3 | −1 |
| 208 | 0xD0 | `ifzi` | off16 | 3 | −1 |
| 209 | 0xD1 | `ifnzi` | off16 | 3 | −1 |
| 210 | 0xD2 | `ifzl` | off16 | 3 | −1 |
| 211 | 0xD3 | `ifnzl` | off16 | 3 | −1 |
| 212 | 0xD4 | `ifeqi` | off16 | 3 | −2 |
| 213 | 0xD5 | `ifnei` | off16 | 3 | −2 |
| 214 | 0xD6 | `iflti` | off16 | 3 | −2 |
| 215 | 0xD7 | `ifgei` | off16 | 3 | −2 |
| 216 | 0xD8 | `ifgti` | off16 | 3 | −2 |
| 217 | 0xD9 | `iflei` | off16 | 3 | −2 |
| 218 | 0xDA | `goto` | off16 | 3 | 0 |
| 219 | 0xDB | `lookupswitch` | lookupswitch table | variable | −1 |
| 220 | 0xDC | `tableswitch` | tableswitch table | variable | −1 |
| 221 | 0xDD | `invoke` | name index | 3 | 0 |
| 222 | 0xDE | `invokealign` | name index | 3 | 0 |
| 223 | 0xDF | `return` | — | 1 | 0 |
| 224 | 0xE0 | `return32` | — | 1 | −1 |
| 225 | 0xE1 | `return64` | — | 1 | −1 |
| 226 | 0xE2 | `returnmem` | ushort | 3 | −1 |
| 227 | 0xE3 | `ext` | ext index | 3 | varies |
