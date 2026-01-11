#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include "analyzer.h"

/* Keyword table (defined once) */
const char keywords[KEYWORD_COUNT][20] = {
    "int","float","char","double","if","else","for","while","do","return",
    "void","break","continue","switch","case","default","long","short",
    "unsigned","signed","static","struct","typedef","const","goto","enum",
    "union","extern","auto","volatile","register","sizeof"
};

/* validate argument (.c extension) */
status validate_arg(char* argv[])
{
    if (!argv || !argv[1]) return e_failure;
    const char *ext = strrchr(argv[1], '.');
    if (ext && strcmp(ext, ".c") == 0) return e_success;
    printf("Unsupported file format (Only accept .c files)\n");
    return e_failure;
}

/* open file and set analyzer->fptr */
status open_file(analyzer *a, const char *filename)
{
    if (!a || !filename) return e_failure;
    a->fptr = fopen(filename, "r");
    if (a->fptr == NULL) {
        printf("Can't open that file: %s\n", filename);
        return e_failure;
    }
    return e_success;
}
/* check space (space, tab, carriage return) but not newline here */
status is_space(char ch)
{
    if (ch == ' ' || ch == '\t' || ch == '\r') return e_success;
    return e_failure;

}

/* Preprocessor: read until newline and print token */
void preprocessor(analyzer *a)
{
    char buffer[MAX_LEN];
    int k = 0;
    int ch;

    if (!a || !a->fptr) return;

    buffer[k++] = '#';
    while ((ch = fgetc(a->fptr)) != EOF && ch != '\n' && k < MAX_LEN - 1) {
        buffer[k++] = (char)ch;
    }
    buffer[k] = '\0';
    a->line++;
    printf("%-18s ->   %-15s\n", "PREPROCESSOR", buffer);
}

/* Comment handler: supports // and /* .. * / */
void comment_handler(analyzer *a, int next)
{
    int ch;
    if (!a || !a->fptr) return;

    if (next == '/') {
        while ((ch = fgetc(a->fptr)) != EOF && ch != '\n');
        if (ch == '\n') a->line++;
    } else if (next == '*') {
        a->command = 1;
        while ((ch = fgetc(a->fptr)) != EOF) {
            if (ch == '\n') a->line++;
            if (ch == '*') {
                int p = fgetc(a->fptr);
                if (p == '/') {
                    a->command = 0;
                    break;
                } else {
                    if (p != EOF) ungetc(p, a->fptr);
                }
            }
        }
    }
}

/* string literal handler */
void stringliteral(analyzer *a)
{
    char buffer[MAX_LEN];
    int k = 0;
    int ch;

    if (!a || !a->fptr) return;

    buffer[k++] = '"';
    while ((ch = fgetc(a->fptr)) != EOF) {
        buffer[k++] = (char)ch;
        if (ch == '"') {
            a->strings = 0;
            break;
        }
        if (ch == '\\') {
            int nxt = fgetc(a->fptr);
            if (nxt == EOF) break;
            if (k < MAX_LEN - 1) buffer[k++] = (char)nxt;
            if (nxt == '\n') a->line++;
        }
        if (ch == '\n') a->line++;
        if (k >= MAX_LEN - 1) break;
    }
    buffer[k] = '\0';
    printf("%-18s ->   %-15s\n", "STRING LITERAL", buffer);
}

/* identifier or keyword extraction */
void iskeyword_OR_identifier(char ch, analyzer *a)
{
    char buffer[MAX_LEN];
    int k = 0;
    int c;

    if (!a || !a->fptr) return;

    buffer[k++] = ch;
    while ((c = fgetc(a->fptr)) != EOF && (isalnum(c) || c == '_')) {
        if (k < MAX_LEN - 1) buffer[k++] = (char)c;
    }
    buffer[k] = '\0';
    if (c != EOF) ungetc(c, a->fptr);

    for (int i = 0; i < KEYWORD_COUNT; ++i) {
        if (strcmp(buffer, keywords[i]) == 0) {
            printf("%-18s ->   %-15s\n", "KEYWORD", buffer);
            return;
        }
    }

    printf("%-18s ->   %-15s\n", "IDENTIFIER", buffer);
}

/* number literal parser */
void number_literal(char ch, analyzer *a)
{
    char buffer[MAX_LEN];
    int k = 0;
    int c;

    if (!a || !a->fptr) return;

    buffer[k++] = ch;
    int seen_dot = 0;
    int seen_exp = 0;

    while ((c = fgetc(a->fptr)) != EOF) {
        if (isdigit(c)) {
            if (k < MAX_LEN - 1) buffer[k++] = (char)c;
            continue;
        }
        if (c == '.' && !seen_dot && !seen_exp) {
            seen_dot = 1;
            buffer[k++] = '.';
            continue;
        }
        if ((c == 'e' || c == 'E') && !seen_exp) {
            seen_exp = 1;
            buffer[k++] = (char)c;
            int p = fgetc(a->fptr);
            if (p == '+' || p == '-') buffer[k++] = (char)p;
            else if (p != EOF) ungetc(p, a->fptr);
            continue;
        }
        break;
    }

    buffer[k] = '\0';
    if (c != EOF) ungetc(c, a->fptr);

    printf("%-18s ->   %-15s\n", "NUMBER", buffer);
}

/* delimiter handling */
void delimiter(char ch, analyzer *a)
{
    if (!a) return;

    switch (ch) {
        case '(': a->parantheses++; printf("%-18s ->   %-15c\n","OPEN PARENTHESIS",ch); break;
        case ')': a->parantheses--; printf("%-18s ->   %-15c\n","CLOSED PARENTHESIS",ch); break;
        case '{': a->braces++;     printf("%-18s ->   %-15c\n","OPEN BRACE",ch); break;
        case '}': a->braces--;     printf("%-18s ->   %-15c\n","CLOSED BRACE",ch); break;
        case ';': printf("%-18s ->   %-15c\n","SEMICOLON",ch); break;
        case ',': printf("%-18s ->   %-15c\n","COMMA",ch); break;
        case '[': printf("%-18s ->   %-15c\n","OPEN BRACKET",ch); break;
        case ']': printf("%-18s ->   %-15c\n","CLOSED BRACKET",ch); break;
        default:  printf("%-18s ->   %-15c\n","DELIM",ch);
    }
}

/* Operator handling */
void Operator(char ch, analyzer *a)
{
    int next;
    if (!a || !a->fptr) return;

    next = fgetc(a->fptr);
    if (next == EOF) {
        printf("%-18s ->   %-15c\n", "OPERATOR", ch);
        return;
    }

    if (ch=='='&&next=='=') { printf("%-18s ->   ==\n","OPERATOR"); return; }
    if (ch=='!'&&next=='=') { printf("%-18s ->   !=\n","OPERATOR"); return; }
    if (ch=='<'&&next=='=') { printf("%-18s ->   <=\n","OPERATOR"); return; }
    if (ch=='>'&&next=='=') { printf("%-18s ->   >=\n","OPERATOR"); return; }
    if (ch=='+'&&next=='+') { printf("%-18s ->   ++\n","OPERATOR"); return; }
    if (ch=='-'&&next=='-') { printf("%-18s ->   --\n","OPERATOR"); return; }
    if (ch=='&'&&next=='&') { printf("%-18s ->   &&\n","OPERATOR"); return; }
    if (ch=='|'&&next=='|') { printf("%-18s ->   ||\n","OPERATOR"); return; }

    ungetc(next, a->fptr);
    printf("%-18s ->   %-15c\n", "OPERATOR", ch);
}

/* main analysis routine */
status do_analyze(char* filename)
{
    analyzer a = {0};
    a.line = 1;

    if (open_file(&a, filename) != e_success) return e_failure;

    int ch;
    while ((ch = fgetc(a.fptr)) != EOF)
{
    /* Skip whitespace */
    if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r')
        continue;

    /* Preprocessor */
    if (ch == '#') {
        preprocessor(&a);
        continue;
    }

    /* Identifier / keyword */
    if (isalpha(ch) || ch == '_') {
        iskeyword_OR_identifier(ch, &a);
        continue;
    }

    /* Number */
    if (isdigit(ch)) {
        number_literal(ch, &a);
        continue;
    }

    /* String literal */
    if (ch == '"') {
        stringliteral(&a);
        continue;
    }

    /* Comment or divide operator */
    if (ch == '/') {
        int next = fgetc(a.fptr);
        if (next == '/' || next == '*') {
            comment_handler(&a, next);
        } else {
            ungetc(next, a.fptr);
            Operator(ch, &a);
        }
        continue;
    }

    /* Delimiters */
    if (strchr("(){}[];,", ch)) {
        delimiter(ch, &a);
        continue;
    }

    /* Operators */
    if (strchr("+-*=<>!&|%", ch)) {
        Operator(ch, &a);
        continue;
    }

    /* If truly unknown */
    printf("%-18s ->   %c\n", "UNKNOWN", ch);
}


    fclose(a.fptr);
    return e_success;
}
