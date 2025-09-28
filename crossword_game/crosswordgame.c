/* crossword.c
   Improved console-based crossword game in C.
   - Robust input handling (fgets + parsing)
   - Validates numeric selection and answer format
   - Updates grid only when answer is correct
   - Graceful handling of EOF / Ctrl+C
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>

#define SIZE 5
#define MAX_WORDS 10
#define MAX_LEN 32
#define BUF 128

typedef struct {
    char answer[MAX_LEN];
    char clue[128];
    int row, col;   /* 0-based */
    char dir;       /* 'A' for across, 'D' for down */
    int len;
    int solved;
} Word;

char solution[SIZE][SIZE];
char display[SIZE][SIZE];
Word words[MAX_WORDS];
int nWords = 0;

void handle_sigint(int sig) {
    (void)sig;
    printf("\n\nInterrupted. Exiting gracefully...\n");
    exit(0);
}

/* Trim leading + trailing whitespace (in-place) */
void trim(char *s) {
    char *p = s;
    /* skip leading */
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    /* strip trailing */
    int len = (int)strlen(s);
    while (len > 0 && isspace((unsigned char)s[len-1])) s[--len] = '\0';
}

/* Remove terminal newline(s) only */
void rstrip(char *s) {
    int len = (int)strlen(s);
    while (len > 0 && (s[len-1] == '\n' || s[len-1] == '\r')) s[--len] = '\0';
}

/* Case-insensitive compare, returns 1 if equal */
int equalsIgnoreCase(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == *b;
}

/* Initialize puzzle: words, solution grid, display grid */
void initPuzzle(void) {
    int i, j;
    for (i = 0; i < SIZE; ++i)
        for (j = 0; j < SIZE; ++j)
            solution[i][j] = '-';

    /* --- Define words here --- */
    nWords = 3;
    strncpy(words[0].answer, "CAT", MAX_LEN-1);
    strncpy(words[0].clue, "1 Across: A small domestic animal that says 'meow'.", sizeof(words[0].clue)-1);
    words[0].row = 0; words[0].col = 0; words[0].dir = 'A'; words[0].solved = 0;

    strncpy(words[1].answer, "DOG", MAX_LEN-1);
    strncpy(words[1].clue, "2 Across: A domestic animal that barks.", sizeof(words[1].clue)-1);
    words[1].row = 2; words[1].col = 0; words[1].dir = 'A'; words[1].solved = 0;

    strncpy(words[2].answer, "RAT", MAX_LEN-1);
    strncpy(words[2].clue, "3 Across: A rodent with a long tail.", sizeof(words[2].clue)-1);
    words[2].row = 4; words[2].col = 0; words[2].dir = 'A'; words[2].solved = 0;

    /* Uppercase answers and set lengths */
    for (i = 0; i < nWords; ++i) {
        for (j = 0; words[i].answer[j]; ++j) {
            words[i].answer[j] = (char)toupper((unsigned char)words[i].answer[j]);
        }
        words[i].len = (int)strlen(words[i].answer);
    }

    /* Place words into solution grid (with basic conflict / bounds checks) */
    for (i = 0; i < nWords; ++i) {
        int r = words[i].row, c = words[i].col;
        for (j = 0; j < words[i].len; ++j) {
            int rr = r + (words[i].dir == 'D' ? j : 0);
            int cc = c + (words[i].dir == 'A' ? j : 0);
            if (rr < 0 || rr >= SIZE || cc < 0 || cc >= SIZE) {
                fprintf(stderr, "ERROR: Word \"%s\" goes out of bounds at (%d,%d).\n",
                        words[i].answer, rr, cc);
                exit(EXIT_FAILURE);
            }
            char ch = words[i].answer[j];
            if (solution[rr][cc] != '-' && solution[rr][cc] != ch) {
                fprintf(stderr, "ERROR: Conflict placing \"%s\" at (%d,%d) existing '%c' vs '%c'.\n",
                        words[i].answer, rr, cc, solution[rr][cc], ch);
                exit(EXIT_FAILURE);
            }
            solution[rr][cc] = ch;
        }
    }

    /* Initialize display grid: '.' for empty, '_' for hidden letters */
    for (i = 0; i < SIZE; ++i)
        for (j = 0; j < SIZE; ++j)
            display[i][j] = (solution[i][j] == '-') ? '.' : '_';
}

/* Print the display grid with simple coordinates */
void displayGrid(void) {
    int i, j;
    printf("\n   ");
    for (j = 0; j < SIZE; ++j) printf("%d ", j + 1);
    printf("\n");
    for (i = 0; i < SIZE; ++i) {
        printf("%d  ", i + 1);
        for (j = 0; j < SIZE; ++j) {
            printf("%c ", display[i][j]);
        }
        printf("\n");
    }
    printf("\n");
}

/* Parse a trimmed string into a clue number.
   Returns:
     >=1 => valid choice
     0  => invalid (not a number or trailing garbage)
    -1  => out of valid range (not between 1..nWords)
*/
int parseChoice(const char *buf) {
    char *endptr = NULL;
    long val = strtol(buf, &endptr, 10);
    if (endptr == buf) return 0; /* no conversion */
    while (*endptr && isspace((unsigned char)*endptr)) endptr++;
    if (*endptr != '\0') return 0; /* garbage after number */
    if (val < 1 || val > nWords) return -1; /* out of range */
    return (int)val;
}

/* Reveal letters for a solved word on the display grid */
void updateDisplayForWord(int idx) {
    int k;
    int r = words[idx].row, c = words[idx].col;
    for (k = 0; k < words[idx].len; ++k) {
        int rr = r + (words[idx].dir == 'D' ? k : 0);
        int cc = c + (words[idx].dir == 'A' ? k : 0);
        display[rr][cc] = solution[rr][cc];
    }
}

/* Keep only alphabetic characters and uppercase them */
void cleanAnswer(const char *in, char *out) {
    int p = 0, i;
    for (i = 0; in[i] != '\0' && p < MAX_LEN - 1; ++i) {
        if (isalpha((unsigned char)in[i])) out[p++] = (char)toupper((unsigned char)in[i]);
    }
    out[p] = '\0';
}

/* Check whether all words are solved */
int allSolved(void) {
    for (int i = 0; i < nWords; ++i) if (!words[i].solved) return 0;
    return 1;
}

/* Main loop */
int main(void) {
    signal(SIGINT, handle_sigint);
    initPuzzle();

    char buf[BUF];
    char ansBuf[BUF];

    printf("=== Console Crossword Game (Improved) ===\n");
    printf("Type the clue number to attempt it. Type 'quit' or 'exit' to leave.\n");

    while (1) {
        displayGrid();
        if (allSolved()) {
            printf("Congratulations! You solved all words!\nFinal grid:\n");
            displayGrid();
            break;
        }

        printf("Clues:\n");
        for (int i = 0; i < nWords; ++i) {
            if (!words[i].solved) printf("%d) %s\n", i + 1, words[i].clue);
        }

        printf("\nEnter clue number to solve (or 'quit'): ");
        if (fgets(buf, sizeof(buf), stdin) == NULL) {
            printf("\nInput error or EOF. Exiting.\n");
            break;
        }
        rstrip(buf);
        trim(buf);
        if (strlen(buf) == 0) { printf("Empty input. Try again.\n"); continue; }
        if (equalsIgnoreCase(buf, "quit") || equalsIgnoreCase(buf, "exit")) {
            printf("Goodbye!\n");
            break;
        }

        int choice = parseChoice(buf);
        if (choice == 0) { printf("Invalid input. Enter a clue number (e.g., 1).\n"); continue; }
        if (choice == -1) { printf("Number out of range. Choose a valid clue number (1-%d).\n", nWords); continue; }

        int idx = choice - 1;
        if (words[idx].solved) { printf("That clue is already solved. Pick another clue.\n"); continue; }

        printf("Enter your answer for clue %d: ", choice);
        if (fgets(ansBuf, sizeof(ansBuf), stdin) == NULL) { printf("\nInput error. Back to menu.\n"); continue; }
        rstrip(ansBuf);

        char cleaned[MAX_LEN];
        cleanAnswer(ansBuf, cleaned);

        if (strlen(cleaned) == 0) {
            printf("Your answer contains no letters. Try again.\n");
            continue;
        }
        if ((int)strlen(cleaned) != words[idx].len) {
            printf("Incorrect length: expected %d letters but got %zu. Try again.\n",
                   words[idx].len, strlen(cleaned));
            continue;
        }

        if (strcmp(cleaned, words[idx].answer) == 0) {
            printf("Correct! \"%s\" placed on the grid.\n", cleaned);
            words[idx].solved = 1;
            updateDisplayForWord(idx);
        } else {
            printf("Incorrect answer. Try again.\n");
        }
    }

    return 0;
}
