/*
 * project.c
 * -----------
 * Java lexical analyzer written in C.
 *
 * Role: Lead Developer & Code Reviewer
 * - Designed overall architecture
 * - Implemented modular code (symbol table, comment handling, error checks)
 * - Ensured assignment requirements are met
 */

 #include <stdio.h>
 #include <string.h>
 #include <ctype.h>
 #include <stdlib.h>
 
 /* ---------- CONFIGURATION CONSTANTS ---------- */
 
 #define MAX_TOKENS        1000
 #define MAX_TOKEN_LEN      64
 #define MAX_COMMENTS      200
 #define MAX_COMMENT_LEN   256
 #define MAX_IDENTIFIERS   200
 
 /* ---------- DATA TYPES ---------- */
 
 typedef enum {
     TYPE_INT,
     TYPE_FLOAT,
     TYPE_DOUBLE,
     TYPE_BOOLEAN,
     TYPE_CHAR,
     TYPE_STRING,
     TYPE_UNKNOWN
 } DataType;
 
 typedef struct {
     char name[MAX_TOKEN_LEN];
     DataType type;
 } Identifier;
 
 /* ---------- GLOBAL SYMBOL TABLE ---------- */
 
 char symbolTokens[MAX_TOKENS][MAX_TOKEN_LEN];
 char symbolAttributes[MAX_TOKENS][MAX_TOKEN_LEN];
 int  symbolCount = 0;
 
 /* ---------- GLOBAL COMMENT LOG ---------- */
 
 char comments[MAX_COMMENTS][MAX_COMMENT_LEN];
 int  commentCount = 0;
 
 /* For multi-line comments */
 int  inMultilineComment = 0;
 char currentComment[MAX_COMMENT_LEN];
 int  currentCommentLen = 0;
 
 /* ---------- IDENTIFIER TABLE ---------- */
 
 Identifier identifiers[MAX_IDENTIFIERS];
 int identifierCount = 0;
 
 /* ---------- DECLARATION CONTEXT STATE ---------- */
 
 DataType currentType = TYPE_UNKNOWN;
 int expectingIdentifier = 0;  /* true after type keyword like int, float */
 int expectingAssignment = 0;  /* true after identifier in declaration */
 int expectingValue = 0;       /* true after '=' in a declaration */
 
 /* ---------- JAVA KEYWORDS ---------- */
 
 const char *keywords[] = {
     "int", "float", "double", "boolean", "char", "String",
     "if", "else", "for", "while", "do", "switch", "case", "default",
     "break", "continue", "return", "public", "private", "protected",
     "class", "static", "void", "new", "import", "package", "true", "false"
 };
 
 const int KEYWORD_COUNT = sizeof(keywords) / sizeof(keywords[0]);
 
 /* ---------- UTILITY: STRING HELPERS ---------- */
 
 int isKeyword(const char *token) {
     for (int i = 0; i < KEYWORD_COUNT; i++) {
         if (strcmp(token, keywords[i]) == 0) {
             return 1;
         }
     }
     return 0;
 }
 
 /* Map type keyword to DataType */
 DataType getTypeFromKeyword(const char *kw) {
     if (strcmp(kw, "int") == 0)     return TYPE_INT;
     if (strcmp(kw, "float") == 0)   return TYPE_FLOAT;
     if (strcmp(kw, "double") == 0)  return TYPE_DOUBLE;
     if (strcmp(kw, "boolean") == 0) return TYPE_BOOLEAN;
     if (strcmp(kw, "char") == 0)    return TYPE_CHAR;
     if (strcmp(kw, "String") == 0)  return TYPE_STRING;
     /* You can treat 'class' as a type-like keyword to avoid false warnings */
     if (strcmp(kw, "class") == 0)   return TYPE_UNKNOWN;
     return TYPE_UNKNOWN;
 }
 
 /* Check if string is a numeric literal (simplified for ints/floats like 3, -4.5, 3.14f) */
 int isNumberLiteral(const char *str) {
     int i = 0;
     int seenDigit = 0;
 
     if (str[i] == '+' || str[i] == '-') {
         i++;
     }
 
     for (; str[i] != '\0'; i++) {
         char c = str[i];
         if (isdigit((unsigned char)c)) {
             seenDigit = 1;
         } else if (c == '.') {
             /* allow one or more dots, no strict check for now */
             continue;
         } else if (c == 'f' || c == 'F') {
             /* float suffix allowed only at the end */
             return (str[i + 1] == '\0') && seenDigit;
         } else {
             return 0; /* something else means not a pure number */
         }
     }
 
     return seenDigit;
 }
 
 /* Is valid identifier start (we disallow '$' for this assignment, even though Java allows it) */
 int isIdentifierStart(char c) {
     return isalpha((unsigned char)c) || c == '_';
 }
 
 /* Is valid identifier part (letters, digits, underscore; no '$', no '#', etc.) */
 int isIdentifierPart(char c) {
     return isalnum((unsigned char)c) || c == '_';
 }
 
 /* Check if token is a valid identifier according to our simplified rules */
 int isValidIdentifier(const char *token) {
     if (!isIdentifierStart(token[0])) {
         return 0;
     }
     for (int i = 1; token[i] != '\0'; i++) {
         if (!isIdentifierPart(token[i])) {
             return 0;
         }
     }
     return 1;
 }
 
 /* ---------- MISSPELLED KEYWORD DETECTION (simple heuristic) ---------- */
 
 int isPossibleMisspelledKeyword(const char *token, char *suggestionOut) {
     if (!isalpha((unsigned char)token[0])) {
         return 0;
     }
 
     size_t lt = strlen(token);
 
     for (int i = 0; i < KEYWORD_COUNT; i++) {
         const char *kw = keywords[i];
         size_t lk = strlen(kw);
         int diff = (int)lt - (int)lk;
         if (diff < 0) diff = -diff;
 
         /* Only consider tokens whose length differs by at most 1 */
         if (diff > 1) continue;
 
         if (lt == lk) {
             int mismatches = 0;
             for (size_t j = 0; j < lt; j++) {
                 if (token[j] != kw[j]) {
                     mismatches++;
                     if (mismatches > 1) break;
                 }
             }
             if (mismatches == 1) {
                 strcpy(suggestionOut, kw);
                 return 1;
             }
         } else if (lt == lk + 1) {
             /* token has one extra character, e.g. "inti" vs "int" */
             if (strncmp(token, kw, lk) == 0) {
                 strcpy(suggestionOut, kw);
                 return 1;
             }
         } else if (lk == lt + 1) {
             /* token missing last char, e.g. "flo" vs "float" (less likely) */
             if (strncmp(kw, token, lt) == 0) {
                 strcpy(suggestionOut, kw);
                 return 1;
             }
         }
     }
     return 0;
 }
 
 /* ---------- IDENTIFIER TABLE FUNCTIONS ---------- */
 
 void addIdentifier(const char *name, DataType type) {
     if (identifierCount >= MAX_IDENTIFIERS) {
         printf("Warning: Identifier table full, cannot add '%s'\n", name);
         return;
     }
 
     /* Avoid duplicates */
     for (int i = 0; i < identifierCount; i++) {
         if (strcmp(identifiers[i].name, name) == 0) {
             return;
         }
     }
 
     strncpy(identifiers[identifierCount].name, name, MAX_TOKEN_LEN - 1);
     identifiers[identifierCount].name[MAX_TOKEN_LEN - 1] = '\0';
     identifiers[identifierCount].type = type;
     identifierCount++;
 }
 
 Identifier* findIdentifier(const char *name) {
     for (int i = 0; i < identifierCount; i++) {
         if (strcmp(identifiers[i].name, name) == 0) {
             return &identifiers[i];
         }
     }
     return NULL;
 }
 
 /* Find similar identifier (for "misspelled identifiers" warnings) */
 int findSimilarIdentifier(const char *token, char *suggestionOut) {
     int found = 0;
     size_t lt = strlen(token);
     int bestDiff = 3; /* require small difference */
 
     for (int i = 0; i < identifierCount; i++) {
         const char *name = identifiers[i].name;
         size_t ln = strlen(name);
         int diff = (int)lt - (int)ln;
         if (diff < 0) diff = -diff;
         if (diff > 2) continue;
 
         /* Quick distance: count mismatches up to shorter length */
         int mismatches = 0;
         size_t minLen = lt < ln ? lt : ln;
         for (size_t j = 0; j < minLen; j++) {
             if (token[j] != name[j]) {
                 mismatches++;
                 if (mismatches > bestDiff) break;
             }
         }
         mismatches += (int)(ln - minLen); /* extra chars */
 
         if (mismatches < bestDiff) {
             bestDiff = mismatches;
             strncpy(suggestionOut, name, MAX_TOKEN_LEN - 1);
             suggestionOut[MAX_TOKEN_LEN - 1] = '\0';
             found = 1;
         }
     }
     return found;
 }
 
 /* ---------- SYMBOL TABLE FUNCTIONS ---------- */
 
 void addSymbol(const char *token, const char *attribute) {
     if (symbolCount >= MAX_TOKENS) {
         printf("Warning: Symbol table full, cannot add token '%s'\n", token);
         return;
     }
     strncpy(symbolTokens[symbolCount], token, MAX_TOKEN_LEN - 1);
     symbolTokens[symbolCount][MAX_TOKEN_LEN - 1] = '\0';
     strncpy(symbolAttributes[symbolCount], attribute, MAX_TOKEN_LEN - 1);
     symbolAttributes[symbolCount][MAX_TOKEN_LEN - 1] = '\0';
     symbolCount++;
 }
 
 /* ---------- COMMENT LOGGING FUNCTIONS ---------- */
 
 void startNewCommentBuffer(void) {
     currentCommentLen = 0;
     currentComment[0] = '\0';
 }
 
 void appendCommentChar(char c) {
     if (currentCommentLen < MAX_COMMENT_LEN - 1) {
         currentComment[currentCommentLen++] = c;
         currentComment[currentCommentLen] = '\0';
     }
 }
 
 void finalizeComment(void) {
     if (commentCount >= MAX_COMMENTS) {
         printf("Warning: comment buffer full, dropping comment: %s\n", currentComment);
         return;
     }
     strncpy(comments[commentCount], currentComment, MAX_COMMENT_LEN - 1);
     comments[commentCount][MAX_COMMENT_LEN - 1] = '\0';
     commentCount++;
 }
 
 /* Remove comments from 'line' into 'codeLine' and log comments */
 void stripCommentsAndLog(const char *line, char *codeLine) {
     int i = 0;
     int j = 0;
 
     while (line[i] != '\0') {
         char c = line[i];
 
         if (inMultilineComment) {
             /* We are already inside a /* ... */ 
             if (c == '*' && line[i + 1] == '/') {
                 appendCommentChar(c);
                 appendCommentChar('/');
                 i += 2;
                 inMultilineComment = 0;
                 finalizeComment();
             } else {
                 appendCommentChar(c);
                 i++;
             }
         } else {
             /* Not in a multiline comment */
             if (c == '/' && line[i + 1] == '/') {
                 /* Single-line comment from here to end */
                 startNewCommentBuffer();
                 appendCommentChar('/');
                 appendCommentChar('/');
                 i += 2;
                 while (line[i] != '\0') {
                     appendCommentChar(line[i]);
                     i++;
                 }
                 finalizeComment();
                 /* Stop processing this line for code */
             } else if (c == '/' && line[i + 1] == '*') {
                 /* Start of multi-line comment */
                 startNewCommentBuffer();
                 appendCommentChar('/');
                 appendCommentChar('*');
                 inMultilineComment = 1;
                 i += 2;
             } else {
                 /* Normal code character */
                 codeLine[j++] = c;
                 i++;
             }
         }
     }
 
     codeLine[j] = '\0';
 }
 
 /* ---------- RELATIONAL OPERATOR CHECK ---------- */
 
 int isValidRelationalOperator(const char *token) {
     /* Allowed relational operators for this assignment */
     const char *validOps[] = { ">", "<", ">=", "<=", "==", "!=", NULL };
     for (int i = 0; validOps[i] != NULL; i++) {
         if (strcmp(token, validOps[i]) == 0) {
             return 1;
         }
     }
     return 0;
 }
 
 /* ---------- CORE TOKEN ANALYSIS ---------- */
 
 void processToken(const char *token, int lineNumber) {
     if (token == NULL || token[0] == '\0') return;
 
     /* 1. Keywords */
     if (isKeyword(token)) {
         addSymbol(token, "Keyword");
 
         /* Data-type or type-like keyword */
         DataType t = getTypeFromKeyword(token);
         if (t != TYPE_UNKNOWN || strcmp(token, "class") == 0) {
             currentType = t;
             expectingIdentifier = 1;
             expectingAssignment = 0;
             expectingValue = 0;
         }
         return;
     }
 
     /* 2. Numbers */
     if (isNumberLiteral(token)) {
         addSymbol(token, "Number");
 
         /* Check for data-type mismatch if we are in a declaration */
         if (expectingValue && currentType == TYPE_INT) {
             if (strchr(token, '.') != NULL || strchr(token, 'f') != NULL || strchr(token, 'F') != NULL) {
                 printf("[Line %d] Error: Data type mismatch. 'int' variable initialized with non-integer value '%s'\n",
                        lineNumber, token);
             }
         }
         expectingValue = 0;
         currentType = TYPE_UNKNOWN;
         return;
     }
 
     /* 3. Identifiers and identifier-related errors */
 
     /* Case: starts with digit but not pure number => invalid identifier like '1number' */
     if (isdigit((unsigned char)token[0])) {
         addSymbol(token, "InvalidIdentifier");
         printf("[Line %d] Error: Identifier '%s' cannot start with a digit.\n",
                lineNumber, token);
         return;
     }
 
     /* Valid identifier (letters, digits, underscore, but no '$', '#', '@', etc.) */
     if (isIdentifierStart(token[0])) {
         if (isValidIdentifier(token)) {
             addSymbol(token, "Identifier");
 
             if (expectingIdentifier) {
                 /* This is a declaration: type keyword + identifier */
                 addIdentifier(token, currentType);
                 expectingIdentifier = 0;
                 expectingAssignment = 1;
             } else {
                 /* This is a use of an identifier: check declaration */
                 Identifier *decl = findIdentifier(token);
                 if (decl == NULL) {
                     char suggestion[MAX_TOKEN_LEN];
                     if (findSimilarIdentifier(token, suggestion)) {
                         printf("[Line %d] Warning: Possible misspelled identifier '%s'. Did you mean '%s'?\n",
                                lineNumber, token, suggestion);
                     } else {
                         printf("[Line %d] Warning: Identifier '%s' used before declaration.\n",
                                lineNumber, token);
                     }
                 }
             }
 
             /* Misspelled keyword detection (inti vs int) */
             char keywordSuggestion[MAX_TOKEN_LEN];
             if (!isKeyword(token) && isPossibleMisspelledKeyword(token, keywordSuggestion)) {
                 printf("[Line %d] Warning: Possible misspelled keyword '%s'. Did you mean '%s'?\n",
                        lineNumber, token, keywordSuggestion);
             }
         } else {
             /* Contains invalid characters, e.g. invalid$id, number@name, etc. */
             addSymbol(token, "InvalidIdentifier");
             printf("[Line %d] Error: Invalid character in identifier '%s'\n",
                    lineNumber, token);
         }
         return;
     }
 
     /* 4. Assignment operator '=' */
     if (strcmp(token, "=") == 0) {
         addSymbol(token, "AssignmentOperator");
         if (expectingAssignment) {
             expectingAssignment = 0;
             expectingValue = 1;
         }
         return;
     }
 
     /* 5. Operators and others */
     addSymbol(token, "Operator");
 
     /* Misplaced relational operators: tokens containing '<' or '>' but not in allowed list */
     if (strchr(token, '<') != NULL || strchr(token, '>') != NULL) {
         if (!isValidRelationalOperator(token)) {
             printf("[Line %d] Error: Misplaced or invalid relational operator '%s'\n",
                    lineNumber, token);
         }
     }
 }
 
 /* Tokenize a comment-free code line using simple delimiters */
 void tokenizeLine(char *codeLine, int lineNumber) {
     const char *delims = " \t\n;(),{}";
     char *token = strtok(codeLine, delims);
 
     while (token != NULL) {
         processToken(token, lineNumber);
         token = strtok(NULL, delims);
     }
 
     /* Reset per-line expectations if line ended without value */
     expectingValue = 0;
 }
 
 /* ---------- MAIN FUNCTION ---------- */
 
 int main(int argc, char *argv[]) {
     const char *filename = "input.java.txt";
 
     if (argc > 1) {
         filename = argv[1];
     }
 
     FILE *fp = fopen(filename, "r");
     if (fp == NULL) {
         printf("Cannot open input file: %s\n", filename);
         return 1;
     }
 
     char line[512];
     int lineNumber = 1;
 
     printf("Lexical analysis started for file: %s\n\n", filename);
 
     while (fgets(line, sizeof(line), fp) != NULL) {
         char codeLine[512];
 
         /* 1. Strip comments, log them; 'codeLine' now has only code */
         stripCommentsAndLog(line, codeLine);
 
         /* 2. Tokenize and analyze this comment-free line */
         tokenizeLine(codeLine, lineNumber);
 
         lineNumber++;
     }
 
     fclose(fp);
 
     /* ----------- OUTPUT SYMBOL TABLE ----------- */
     printf("\n==== SYMBOL TABLE ====\n");
     printf("%-20s | %-20s\n", "Token", "Attribute");
     printf("----------------------------------------------\n");
     for (int i = 0; i < symbolCount; i++) {
         printf("%-20s | %-20s\n", symbolTokens[i], symbolAttributes[i]);
     }
 
     /* ----------- OUTPUT COMMENTS ----------- */
     printf("\n==== COMMENTS FOUND ====\n");
     if (commentCount == 0) {
         printf("No comments found.\n");
     } else {
         for (int i = 0; i < commentCount; i++) {
             printf("[%d] %s\n", i + 1, comments[i]);
         }
     }
 
     printf("\nLexical analysis finished.\n");
     return 0;
 }
 