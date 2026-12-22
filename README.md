# Source Code Comment Stripper & Bracket Linter

A C program that uses a finite-state machine (FSM) to strip single-line (`//`) and multi-line (`/* */`) comments from a `.c` file while preserving string and character literals, writes the cleaned code to `output.c`, and reports unmatched, mismatched, or unclosed brackets with line numbers.

## Features
- Removes `//` and `/* */` comments while preserving line numbers
- Leaves string literals (`"..."`), character literals (`'...'`), and escape sequences (`\"`, `\'`, `\\`) untouched
- Uses a dynamic stack (`malloc` / `realloc` / `free`) to track `(`, `{`, and `[` with line numbers
- Reports unmatched closing brackets, mismatched brackets, unclosed brackets, unclosed block comments, and unterminated literals
- Prints a final error summary and returns a non-zero exit code (`2`) when lint errors are found (`1` for usage/I/O errors, `0` when clean)

## Repository Contents
| File | Description |
| :--- | :--- |
| `main.c` | Complete FSM comment stripper and bracket linter source code |
| `input1.c` | Test case 1: comments, literals, and deliberate bracket errors |
| `input2.c` | Test case 2: corrected version with all brackets properly closed |
| `input3.c` | Test case 3: unmatched closing bracket and unclosed block comment |
| `output.c` | Generated comment-free output from the most recent run |

## How to Compile and Run
```bash
gcc main.c -o main.exe
./main.exe input1.c
```
On Windows Command Prompt (`cmd`):
```cmd
gcc main.c -o main.exe
main.exe input1.c
```

## Test Cases
- **`input1.c`** — Reports 4 errors (mismatched `}` and unclosed `[`, `{`, `{`).
- **`input2.c`** — Reports all brackets are properly closed.
- **`input3.c`** — Reports 2 errors (unmatched `}` and unclosed block comment).

## FSM States
`NORMAL`, `LINE_COMMENT`, `BLOCK_COMMENT`, `STRING`, `CHAR_LITERAL`, `ESCAPE`
