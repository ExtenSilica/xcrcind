# Measured programs

The C the ExtenSilica server measures. `xs_ref` is the software and `xs_acc` uses the
extension. Both write the same bytes, and the server compares them.

| File | Software side |
| --- | --- |
| `xs_user.c` | CRC-32 by slicing-by-4 (4 KB of tables), CRC-16 by word folding |
| `xs_second.c` | both CRCs by folding, no tables |

`manifest` describes the core of each side and `gen_input.py` writes the input. `xs.h`
comes from the server; on any other system, declare the two functions yourself.
