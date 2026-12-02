#include <assert.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <ctype.h>

// TODO: Implement parser combinators using String_View

#ifndef UTILS_H
#define UTILS_H

// Dynamic Array

#define da_reserve(da, additional)\
    do {\
        if (((da)->count + additional) > (da)->capacity) {\
            if ((da)->capacity == 0) {\
                (da)->capacity = 1;\
            }\
            while (((da)->count + additional) > (da)->capacity) {\
                (da)->capacity *= 2;\
            }\
            (da)->data = realloc((da)->data, (da)->capacity * sizeof(*(da)->data));\
        }\
    } while (0)

#define da_insert(da, index, value)\
    do {\
        da_reserve((da), 1);\
        memmove((da)->data + (index) + 1, (da)->data + (index),\
        ((da)->count++ - (index)) * sizeof(*(da)->data));\
        (da)->data[index] = (value);\
    } while (0)

#define da_remove(da, index)\
    do {\
        memmove((da)->data + (index), (da)->data + (index) + 1,\
        ((da)->count-- - (index)) * sizeof(*(da)->data));\
    } while (0)

#define da_push(da, value)\
    do {\
        da_reserve((da), 1);\
        (da)->data[(da)->count++] = (value);\
    } while (0)

#define da_enqueue(da, value)\
    do {\
        da_reserve((da), 1);\
        (da)->data[((da)->front + (da)->count++) % (da)->capacity] = (value);\
    } while (0)

#define da_append_raw(da, other, other_count)\
    do {\
        da_reserve((da), (other_count));\
        memcpy((da)->data + (da)->count, (other), (other_count) * sizeof(*(da)->data));\
        (da)->count += (other_count);\
    } while (0)

#define da_append(da, other) da_append_raw((da), (other)->data, (other)->count)

#define da_at(da, i) (da)->data[assert((da)->count > i), i]
#define da_queue_at(da, i) (da)->data[assert((da)->count > i), ((da)->front + i) % (da)->capacity]
#define da_first(da) (da)->data[assert((da)->count > 0), 0]
#define da_last(da) (da)->data[assert((da)->count > 0), (da)->count - 1]
#define da_pop(da) (da)->data[assert((da)->count > 0), --(da)->count]
#define da_dequeue(da) (da)->data[assert((da)->count > 0),\
                                  --(da)->count,\
                                  (da)->front = ((da)->front + 1) % (da)->capacity,\
                                  ((da)->front == 0 ? (da)->capacity : (da)->front) - 1]

// Command and Building
typedef struct {
    const char **data;
    size_t count;
    size_t capacity;
} Cmd;

#define cmd_append(cmd, ...) cmd_append_parts((cmd),\
    sizeof((const char*[]){__VA_ARGS__})/sizeof(const char*), (const char*[]){__VA_ARGS__})
int cmd_run(Cmd * cmd);
bool is_older_file(const char *f1, const char *f2);

// String Builder and View

typedef struct {
    char *data;
    size_t count;
    size_t capacity;
} String_Builder;

typedef struct {
    const char *data;
    size_t count;
} String_View;

#define SV_FMT "%.*s"
#define SV_ARG(sv) (int)(sv).count, (sv).data

int sb_appendf(String_Builder * sb, const char *fmt, ...);
bool sb_read_file(String_Builder * sb, const char *path);

String_View sv_from_parts(const char *cstr, size_t count);
String_View sv_from_sb(String_Builder sb);
String_View sv_from_cstr(const char *cstr);

bool sv_eq(String_View a, String_View b);
bool sv_eq_cstr(String_View sv, char *cstr);

bool sv_starts_with(String_View sv, String_View start);
bool sv_ends_with(String_View sv, String_View end);

int sv_find_char(String_View sv, char pattern);
int sv_find_pred(String_View sv, int (*pattern)(int));
int sv_find_sv(String_View sv, String_View pattern);
int sv_find_cstr(String_View sv, char *pattern);

int sv_find_nth_char(String_View sv, char pattern, int nth);
int sv_find_nth_pred(String_View sv, int (*pattern)(int), int nth);
int sv_find_nth_sv(String_View sv, String_View pattern, int nth);
int sv_find_nth_cstr(String_View sv, char *pattern, int nth);

String_View sv_slice(String_View sv, size_t start, size_t end);
String_View sv_slice_start(String_View sv, size_t start);
String_View sv_slice_end(String_View sv, size_t end);

String_View sv_split_at(String_View * sv, size_t n);
String_View sv_rsplit_at(String_View * sv, size_t n);
String_View sv_split_delim(String_View * sv, char delim);
String_View sv_rsplit_delim(String_View * sv, char delim);

String_View sv_trim(String_View sv);
String_View sv_trim_start(String_View sv);
String_View sv_trim_end(String_View sv);

bool sv_parse_any_char(char *out, String_View *sv);
bool sv_parse_char(String_View *sv, char expect);
bool sv_parse_char_if(char *out, String_View *sv, int (*pred)(int));
bool sv_parse_sv(String_View *sv, String_View expect);
bool sv_parse_size_t(size_t *out, String_View *sv);
bool sv_parse_int(int *out, String_View *sv);
bool sv_parse_float(float *out, String_View *sv);
bool sv_parse_strlit(String_View *out, String_View *sv);

#endif                          // UTILS_H

#ifdef UTILS_IMPLEMENTATION

void cmd_append_parts(Cmd *cmd, size_t n, const char **args) {
    for (size_t i = 0; i < n; i++) {
        da_push(cmd, args[i]);
    }
}

int cmd_run(Cmd *cmd) {
    printf("[CMD] ");
    for (size_t i = 0; i < cmd->count; i++) {
        printf("%s", cmd->data[i]);
        if (i < cmd->count - 1) {
            printf(" ");
        } else {
            printf("\n");
        }
    }
    da_push(cmd, NULL);

    pid_t pid = fork();

    switch (pid) {
    case -1:
        perror("fork");
        exit(1);
    case 0:
        execvp(cmd->data[0], (char *const *) cmd->data);
        perror("execvp");
        exit(1);
    default:
        int status;
        wait(&status);

        if (WIFEXITED(status)) {
            cmd->count = 0;
            return WEXITSTATUS(status);
        } else {
            exit(1);
        }
    }
}

// TODO: add error checking
bool is_older_file(const char *f1, const char *f2) {
    struct stat attr1, attr2;
    stat(f1, &attr1);
    stat(f2, &attr2);
    return attr1.st_mtime < attr2.st_mtime;
}

int isnotspace(int c) {
    return c != ' ' && c != '\t' && c != '\n';
}

int sb_appendf(String_Builder *sb, const char *fmt, ...) {
    va_list args;

    va_start(args, fmt);
    int n = vsnprintf(NULL, 0, fmt, args);
    va_end(args);

    da_reserve(sb, n + 1);
    char *dest = sb->data + sb->count;

    va_start(args, fmt);
    vsnprintf(dest, n + 1, fmt, args);
    va_end(args);

    sb->count += n;

    return n;
}

bool sb_read_file(String_Builder *sb, const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp)
        return -1;

    fseek(fp, 0, SEEK_END);
    int n = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    da_reserve(sb, n);
    fread(sb->data + sb->count, n, 1, fp);
    sb->count += n;

    return 0;
}

String_View sv_from_parts(const char *data, size_t count) {
    return (String_View) {
    .data = data,.count = count,};
}

String_View sv_from_sb(String_Builder sb) {
    return sv_from_parts(sb.data, sb.count);
}

String_View sv_from_cstr(const char *cstr) {
    size_t len = 0;

    while (*(cstr + len) != '\0')
        len++;

    return sv_from_parts(cstr, len);
}

bool sv_eq(String_View a, String_View b) {
    if (a.count != b.count)
        return false;

    for (size_t i = 0; i < a.count; i++) {
        if (a.data[i] != b.data[i])
            return false;
    }

    return true;
}

bool sv_eq_cstr(String_View sv, char *cstr) {
    for (size_t i = 0; i < sv.count; i++) {
        if (cstr[i] == '\0' || sv.data[i] != cstr[i])
            return false;
    }

    return cstr[sv.count] == '\0';
}

bool sv_starts_with(String_View sv, String_View start) {
    return sv_eq(sv_slice_start(sv, start.count), start);
}

bool sv_ends_with(String_View sv, String_View end) {
    return sv_eq(sv_slice_end(sv, sv.count - end.count), end);
}

int sv_find_char(String_View sv, char pattern) {
    return sv_find_nth_char(sv, pattern, 1);
}

int sv_find_pred(String_View sv, int (*pattern)(int)) {
    return sv_find_nth_pred(sv, pattern, 1);
}

int sv_find_sv(String_View sv, String_View pattern) {
    return sv_find_nth_sv(sv, pattern, 1);
}

int sv_find_cstr(String_View sv, char *pattern) {
    return sv_find_nth_cstr(sv, pattern, 1);
}

int sv_find_nth_char(String_View sv, char pattern, int nth) {
    int count = 0;

    if (nth == 0)
        return -1;

    if (nth > 0) {
        for (size_t i = 0; i < sv.count; i++) {
            if (sv.data[i] == pattern) {
                count++;
                if (count == nth)
                    return i;
            }
        }
    } else {
        for (int i = sv.count - 1; i >= 0; i--) {
            if (sv.data[i] == pattern) {
                count--;
                if (count == nth)
                    return i;
            }
        }
    }

    return -1;
}

int sv_find_nth_pred(String_View sv, int (*pattern)(int), int nth) {
    int count = 0;

    if (nth == 0)
        return -1;

    if (nth > 0) {
        for (size_t i = 0; i < sv.count; i++) {
            if (pattern(sv.data[i])) {
                count++;
                if (count == nth)
                    return i;
            }
        }
    } else {
        for (int i = sv.count - 1; i >= 0; i--) {
            if (pattern(sv.data[i])) {
                count--;
                if (count == nth)
                    return i;
            }
        }
    }

    return -1;
}

int sv_find_nth_sv(String_View sv, String_View pattern, int nth) {
    int count = 0;

    if (nth == 0 || pattern.count == 0)
        return -1;

    if (nth > 0) {
        for (size_t i = 0; i < sv.count - pattern.count + 1; i++) {
            if (sv_starts_with(sv_slice_end(sv, i), pattern)) {
                count++;
                if (count == nth)
                    return i;
            }
        }
    } else {
        for (int i = sv.count; i > (int) pattern.count - 1; i--) {
            if (sv_ends_with(sv_slice_start(sv, i), pattern)) {
                count--;
                if (count == nth)
                    return i - pattern.count;
            }
        }
    }

    return -1;
}

int sv_find_nth_cstr(String_View sv, char *pattern, int nth) {
    return sv_find_nth_sv(sv, sv_from_cstr(pattern), nth);
}

String_View sv_slice(String_View sv, size_t start, size_t end) {
    return sv_from_parts(sv.data + start, end - start);
}

String_View sv_slice_start(String_View sv, size_t end) {
    return sv_slice(sv, 0, end);
}

String_View sv_slice_end(String_View sv, size_t start) {
    return sv_slice(sv, start, sv.count);
}

String_View sv_split_at(String_View *sv, size_t n) {
    String_View result = sv_from_parts(sv->data, n);
    sv->data += n;
    sv->count -= n;
    return result;
}

String_View sv_rsplit_at(String_View *sv, size_t n) {
    String_View result = sv_from_parts(sv->data + n, sv->count - n);
    sv->count = n;
    return result;
}

String_View sv_split_delim(String_View *sv, char delim) {
    int pos = sv_find_char(*sv, delim);
    String_View result = *sv;

    if (pos < 0) {
        *sv = (String_View) {
        };
    } else {
        result = sv_slice_start(sv_split_at(sv, pos + 1), pos);
    }

    return result;
}

String_View sv_rsplit_delim(String_View *sv, char delim) {
    int pos = sv_find_nth_char(*sv, delim, -1);
    String_View result = *sv;

    if (pos < 0) {
        *sv = (String_View) {
        };
    } else {
        result = sv_slice_end(sv_rsplit_at(sv, pos), 1);
    }

    return result;
}

String_View sv_trim(String_View sv) {
    return sv_trim_end(sv_trim_start(sv));
}

String_View sv_trim_start(String_View sv) {
    return sv_slice_end(sv, sv_find_pred(sv, isnotspace));
}

String_View sv_trim_end(String_View sv) {
    return sv_slice_start(sv, sv_find_nth_pred(sv, isnotspace, -1) + 1);
}

bool sv_parse_any_char(char *out, String_View *sv) {
    if (sv->count > 0) {
	if (out) *out = da_first(sv);
	sv_split_at(sv, 1);
	return true;
    } else {
	return false;
    }
}

bool sv_parse_char(String_View *sv, char expect) {
    if (sv->count > 0 && da_first(sv) == expect) {
	sv_split_at(sv, 1);
	return true;
    } else {
	return false;
    }
}

bool sv_parse_char_if(char *out, String_View *sv, int (*pred)(int)) {
    if (sv->count > 0 && pred(da_first(sv))) {
	if (out) *out = da_first(sv);
	sv_split_at(sv, 1);
	return true;
    } else {
	return false;
    }
}

bool sv_parse_sv(String_View *sv, String_View expect) {
    if (sv_starts_with(*sv, expect)) {
	sv_split_at(sv, expect.count);
	return true;
    } else {
	return false;
    }
}

bool sv_parse_size_t(size_t *out, String_View *sv) {
    char ch;

    if (!sv_parse_char_if(&ch, sv, isdigit)) return false;
    *out = ch - '0';

    while (sv_parse_char_if(&ch, sv, isdigit)) {
	*out *= 10;
	*out += ch - '0';
    }

    return true;
}

bool sv_parse_int(int *out, String_View *sv) {
    String_View backup = *sv;
    bool neg = sv_parse_char(sv, '-');
    size_t n = 0;

    if (!sv_parse_size_t(&n, sv)) {
	*sv = backup;
	return false;
    }

    *out = (int)n;
    if (neg) *out *= -1;
    return true;
}

bool sv_parse_float(float *f, String_View *sv) {
    String_View backup = *sv;
    int integer_part;
    size_t fractional_part;

    if (!sv_parse_int(&integer_part, sv)) return false;

    if (!sv_parse_char(sv, '.')) {
	*sv = backup;
	return false;
    }

    if (!sv_parse_size_t(&fractional_part, sv)) {
	*sv = backup;
	return false;
    }

    *f = fractional_part;
    while (*f > 1.0) *f /= 10;
    *f += integer_part;

    return true;
}

char escape_char(char escape) {
    switch (escape) {
    case '"':  return '"';
    case '\\': return '\\';
    case 'n':  return '\n';
    case 't':  return '\t';
    case '0':  return '\0';
    default:
	fprintf(stderr, "ERROR: Invalid escape sequence '\\%c'\n", escape);
	exit(1);
    }
}

bool sv_parse_strlit(String_View *out, String_View *sv) {
    String_View backup = *sv;
    String_Builder sb = {};
    char ch;

    if (!sv_parse_char(sv, '"')) return false;

    while (sv_parse_any_char(&ch, sv)) {
	switch (ch) {
	case '"':
	    *out = sv_from_sb(sb);
	    return true;
	case '\\':
	    if (!sv_parse_any_char(&ch, sv)) break;
	    da_push(&sb, escape_char(ch));
	    break;
	default:
	    da_push(&sb, ch);
	}
    }

    *sv = backup;
    return false;
}

#endif                          // UTILS_IMPLEMENTATION
