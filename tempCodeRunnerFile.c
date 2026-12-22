/*
 * Source Code Comment Stripper & Bracket Linter
 *
 * Reads a C source file (path given as a command line argument), removes
 * single-line (//) and multi-line comments while leaving string and
 * character literals untouched, writes the result to output.c, and reports
 * unmatched / mismatched / unclosed brackets with line numbers. The number
 * of errors found is counted and shown in a final summary.
 *
 * Approach: a finite-state machine (FSM) reads the file one character at a
 * time. The current state decides how each character is treated. A stack
 * (dynamic array of structures) remembers every opening bracket and the
 * line on which it appeared.
 *
 * Usage: main <input_file.c>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Symbolic constant: starting size of the bracket stack. */
#define INITIAL_STACK_CAPACITY 100

/* Enumeration: the states of the FSM. */
enum State {
    NORMAL,         /* ordinary code                                  */
    LINE_COMMENT,   /* inside a // comment                            */
    BLOCK_COMMENT,  /* inside a block comment                         */
    STRING,         /* inside a "string literal"                      */
    CHAR_LITERAL,   /* inside a 'character literal'                  */
    ESCAPE          /* character right after a backslash in a literal */
};

/* Union: the data stored for a bracket (only the character is used). */
union TokenData {
    char bracket_char;
    int dummy;
};

/* Structure: one stack entry = bracket character + line it was opened on. */
struct Bracket {
    union TokenData data;
    int line_number;
};

/* Structure: dynamic stack of brackets. */
struct Stack {
    struct Bracket *items;  /* heap-allocated array */
    int top;                /* index of the top item, -1 when empty */
    int capacity;           /* number of entries allocated */
};

/* Function prototypes. */
void initStack(struct Stack *s, int capacity);
void push(struct Stack *s, char bracket, int line);
struct Bracket pop(struct Stack *s);
int isEmpty(struct Stack *s);
void freeStack(struct Stack *s);
int processFile(FILE *inputFile, FILE *outputFile, struct Stack *bracketStack);
int reportUnclosedBrackets(struct Stack *s);

int main(int argc, char *argv[]) {
    int errorCount = 0;   /* lint errors found in the source file    */
    int ioFailed = 0;     /* set to 1 if reading or writing failed   */

    /* Command line argument check: exactly one input file is expected. */
    if (argc != 2) {
        printf("Usage: %s <input_file.c>\n", argv[0]);
        return 1;
    }

    /* Refuse to run on the output file itself: opening it for writing
       would erase the input before it is read. */
    if (strcmp(argv[1], "output.c") == 0) {
        printf("Error: The input file must not be named output.c.\n");
        return 1;
    }

    /* Open the input file for reading. */
    FILE *inputFile = fopen(argv[1], "r");
    if (inputFile == NULL) {
        printf("Error: Could not open input file %s\n", argv[1]);
        return 1;
    }

    /* Open the output file for writing the comment-free source. */
    FILE *outputFile = fopen("output.c", "w");
    if (outputFile == NULL) {
        printf("Error: Could not create output file.\n");
        fclose(inputFile);
        return 1;
    }

    struct Stack bracketStack;
    initStack(&bracketStack, INITIAL_STACK_CAPACITY);

    printf("Parsing %s...\n", argv[1]);

    errorCount += processFile(inputFile, outputFile, &bracketStack);

    /* Anything still on the stack was never closed. */
    errorCount += reportUnclosedBrackets(&bracketStack);

    /* Report a final verdict: success is only claimed when nothing was found. */
    if (errorCount == 0) {
        printf("\nBracket Linter: All brackets are properly closed.\n");
    } else {
        printf("\nLinter finished with %d error(s).\n", errorCount);
    }

    /* Detect read or write failures instead of treating them as end of file. */
    if (ferror(inputFile)) {
        printf("Error: A read error occurred while reading %s\n", argv[1]);
        ioFailed = 1;
    }
    if (fclose(outputFile) != 0) {
        printf("Error: Could not write output.c completely.\n");
        ioFailed = 1;
    }
    fclose(inputFile);
    freeStack(&bracketStack);

    if (ioFailed) {
        return 1;
    }
    printf("Processing complete. Check output.c for stripped source.\n");
    return (errorCount > 0) ? 2 : 0;   /* non-zero exit status when lint errors exist */
}

/* Allocate the stack's array on the heap (dynamic memory allocation). */
void initStack(struct Stack *s, int capacity) {
    s->capacity = capacity;
    s->top = -1;
    s->items = (struct Bracket *)malloc(capacity * sizeof(struct Bracket));
    if (s->items == NULL) {
        printf("Fatal Error: Memory allocation failed.\n");
        exit(1);
    }
}

/* Push a bracket; double the capacity with realloc when the stack is full. */
void push(struct Stack *s, char bracket, int line) {
    if (s->top == s->capacity - 1) {
        int newCapacity = s->capacity * 2;
        struct Bracket *bigger =
            (struct Bracket *)realloc(s->items, newCapacity * sizeof(struct Bracket));
        if (bigger == NULL) {
            printf("Fatal Error: Memory reallocation failed.\n");
            free(s->items);
            exit(1);
        }
        s->items = bigger;
        s->capacity = newCapacity;
    }
    s->top++;
    s->items[s->top].data.bracket_char = bracket;
    s->items[s->top].line_number = line;
}

/* Remove and return the top bracket (caller must check isEmpty first). */
struct Bracket pop(struct Stack *s) {
    return s->items[s->top--];
}

/* Return 1 if the stack has no brackets, otherwise 0. */
int isEmpty(struct Stack *s) {
    return s->top == -1;
}

/* Release the heap memory used by the stack. */
void freeStack(struct Stack *s) {
    free(s->items);
}

/*
 * FSM parser: reads the input one character at a time, copies code and
 * literals to the output, drops comments, and checks bracket matching.
 * currentLine counts input lines so errors show the line number.
 * Returns the number of errors it reported.
 */
int processFile(FILE *inputFile, FILE *outputFile, struct Stack *bracketStack) {
    enum State currentState = NORMAL;
    enum State returnState = NORMAL; /* state to go back to after an escape */
    int currentLine = 1;
    int commentStartLine = 0;        /* line where the open block comment began */
    int literalStartLine = 0;        /* line where the open string/char began   */
    int errors = 0;                  /* errors reported by this function        */
    int ch, next_ch;

    while ((ch = fgetc(inputFile)) != EOF) {

        switch (currentState) {

            case NORMAL:
                if (ch == '/') {
                    /* Look one character ahead to detect a comment. */
                    next_ch = fgetc(inputFile);
                    if (next_ch == '/') {
                        currentState = LINE_COMMENT;
                    } else if (next_ch == '*') {
                        currentState = BLOCK_COMMENT;
                        commentStartLine = currentLine;
                        /* A space keeps tokens around the comment apart. */
                        fputc(' ', outputFile);
                    } else {
                        /* Just a division sign: keep it, push back the lookahead. */
                        fputc(ch, outputFile);
                        if (next_ch != EOF) {
                            ungetc(next_ch, inputFile);
                        }
                    }
                }
                else if (ch == '"') {
                    currentState = STRING;
                    literalStartLine = currentLine;
                    fputc(ch, outputFile);
                }
                else if (ch == '\'') {
                    currentState = CHAR_LITERAL;
                    literalStartLine = currentLine;
                    fputc(ch, outputFile);
                }
                else {
                    if (ch == '(' || ch == '{' || ch == '[') {
                        /* Opening bracket: remember it with its line. */
                        push(bracketStack, (char)ch, currentLine);
                    }
                    else if (ch == ')' || ch == '}' || ch == ']') {
                        if (isEmpty(bracketStack)) {
                            printf("Linter Error: Unmatched closing bracket '%c' at line %d\n",
                                   ch, currentLine);
                            errors++;
                        } else {
                            struct Bracket openBracket = pop(bracketStack);
                            if ((ch == ')' && openBracket.data.bracket_char != '(') ||
                                (ch == '}' && openBracket.data.bracket_char != '{') ||
                                (ch == ']' && openBracket.data.bracket_char != '[')) {
                                /* The opening bracket is consumed by this closing one. */
                                printf("Linter Error: Mismatched bracket '%c' at line %d "
                                       "(opened with '%c' at line %d)\n",
                                       ch, currentLine, openBracket.data.bracket_char,
                                       openBracket.line_number);
                                errors++;
                            }
                        }
                    }

                    if (ch == '\n') currentLine++;
                    fputc(ch, outputFile);
                }
                break;

            case LINE_COMMENT:
                /* Skip everything up to the end of the line; keep the newline. */
                if (ch == '\n') {
                    currentState = NORMAL;
                    currentLine++;
                    fputc(ch, outputFile);
                }
                break;

            case BLOCK_COMMENT:
                if (ch == '\n') {
                    currentLine++;
                    /* Keep the newline so output lines match input lines. */
                    fputc(ch, outputFile);
                }
                else if (ch == '*') {
                    next_ch = fgetc(inputFile);
                    if (next_ch == '/') {
                        currentState = NORMAL; /* comment closed */
                    } else if (next_ch != EOF) {
                        ungetc(next_ch, inputFile); /* may be another '*' or '\n' */
                    }
                }
                break;

            case STRING:
                fputc(ch, outputFile);
                if (ch == '\\') {
                    returnState = STRING;  /* remember we were inside a string */
                    currentState = ESCAPE;
                } else if (ch == '"') {
                    currentState = NORMAL;
                } else if (ch == '\n') {
                    currentLine++;
                }
                break;

            case CHAR_LITERAL:
                fputc(ch, outputFile);
                if (ch == '\\') {
                    returnState = CHAR_LITERAL; /* remember we were inside a char literal */
                    currentState = ESCAPE;
                } else if (ch == '\'') {
                    currentState = NORMAL;
                } else if (ch == '\n') {
                    currentLine++;
                }
                break;

            case ESCAPE:
                /* The escaped character is copied as is (e.g. \" or \'). */
                fputc(ch, outputFile);
                if (ch == '\n') currentLine++;  /* backslash-newline continuation */
                currentState = returnState;
                break;
        }
    }

    /* End of file reached: report anything left open in the FSM. */
    if (currentState == BLOCK_COMMENT) {
        printf("Linter Error: Unclosed block comment starting at line %d\n", commentStartLine);
        errors++;
    } else if (currentState == STRING || currentState == CHAR_LITERAL ||
               currentState == ESCAPE) {
        printf("Linter Error: Unterminated string/character literal starting at line %d\n",
               literalStartLine);
        errors++;
    }
    return errors;
}

/* Report every bracket still on the stack (opened but never closed).
   Returns how many were reported. */
int reportUnclosedBrackets(struct Stack *s) {
    int count = 0;
    if (!isEmpty(s)) {
        printf("\n--- Linter Report: Unclosed Brackets ---\n");
        while (!isEmpty(s)) {
            struct Bracket b = pop(s);
            printf("Error: Unclosed bracket '%c' at line %d\n",
                   b.data.bracket_char, b.line_number);
            count++;
        }
    }
    return count;
}