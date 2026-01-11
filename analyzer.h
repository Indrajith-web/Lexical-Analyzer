#ifndef ANALYZER_H
#define ANALYZER_H

#include<stdio.h>

#define MAX_LEN 128
#define KEYWORD_COUNT 32

typedef enum
{
    e_failure=1,
    e_success=0
}status;

typedef struct 
{
    FILE *fptr;
    int line;
    int braces;
    int parantheses;
    int strings;
    int command;
}analyzer;

status validate_arg(char *argv[]);
status open_file(analyzer *a, const char *filename);
status do_analyze(char *filename);
status is_space(char ch);
void is_command(char ch, analyzer *a);
void preprocessor(analyzer *a);
void iskeyword_OR_identifier(char ch, analyzer *a);
void number_literal(char ch, analyzer *a);
void Operator(char ch, analyzer *a);
void delimiter(char ch, analyzer *a);
void comment_handler(analyzer *a, int next);
void stringliteral(analyzer *a);

#endif
