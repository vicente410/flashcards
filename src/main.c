#include <stdio.h>
#define UTILS_IMPLEMENTATION
#include "utils.h"
#include <time.h>
#include "raylib.h"

typedef struct {
    size_t day;
    size_t month;
    size_t year;
} Date;

typedef struct {
    String_View front;
    String_View back;
    Date due;
    size_t interval;
    float ease;
} Card;

typedef struct {
    Card **data;
    size_t count;
    size_t capacity;
} Deck;

typedef struct {
    Card **data;
    size_t front;
    size_t count;
    size_t capacity;
} Reviews;

Date current_date() {
    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    return (Date) {
	.year = tm.tm_year + 1900,
	.month = tm.tm_mon + 1,
	.day = tm.tm_mday,
    };
}

int date_cmp(Date d1, Date d2) {
    if (d1.year != d2.year) return d1.year - d2.year;
    if (d1.month != d2.month) return d1.month - d2.month;
    return d1.day - d2.day;
}

int card_cmp_by_due(const void* p1, const void* p2) {
    return date_cmp(((Card*)p1)->due, ((Card*)p2)->due);
}

size_t days_of_month(size_t month, size_t year) {
    switch (month) {
    case 1: return 31;
    case 2: return (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) ? 29 : 28;
    case 3: return 31;
    case 4: return 30;
    case 5: return 31;
    case 6: return 30;
    case 7: return 31;
    case 8: return 31;
    case 9: return 30;
    case 10: return 31;
    case 11: return 30;
    case 12: return 31;
    default: return 0;
    }
}

Date date_add_interval(Date date, size_t interval) {
    while (interval > 0) {
	size_t days_end_of_month = days_of_month(date.month, date.year) - date.day;

	if (interval < days_end_of_month) {
	    date.day += interval;
	    break;
	}

	interval -= days_end_of_month;
	date.day = 1;
	date.month += 1;
	if (date.month > 12) {
	    date.year += 1;
	    date.month = 1;
	}
    }

    return date;
}

bool parse_date(Date *date, String_View *sv) {
    if (!sv_parse_size_t(&date->year, sv)) return false;
    if (!sv_parse_char(sv, '-')) return false;
    if (!sv_parse_size_t(&date->month, sv)) return false;
    if (!sv_parse_char(sv, '-')) return false;
    if (!sv_parse_size_t(&date->day, sv)) return false;
    return true;
}

bool load_deck(Deck *deck, const char* filepath) {
    String_Builder sb = {};
    String_View sv = {};

    sb_read_file(&sb, filepath);
    sv = sv_from_sb(sb);
    if (!sv_parse_sv(&sv, sv_from_cstr("front,back,due,interval,ease\n"))) return false;

    while (sv.count > 0) {
	Card *card = (Card*)malloc(sizeof(Card));

	if (!sv_parse_strlit(&card->front, &sv)) return false;
	if (!sv_parse_char(&sv, ',')) return false;
	if (!sv_parse_strlit(&card->back, &sv)) return false;
	if (!sv_parse_char(&sv, ',')) return false;
	if (!parse_date(&card->due, &sv)) return false;
	if (!sv_parse_char(&sv, ',')) return false;

	if (!sv_parse_size_t(&card->interval, &sv)) return false;
	if (card->interval == 0) {
	    fprintf(stderr, "%s: error: invalid card interval", filepath);
	    exit(1);
	}
	if (!sv_parse_char(&sv, ',')) return false;

	if (!sv_parse_float(&card->ease, &sv)) return false;

	if (card->ease <= 1.0) {
	    fprintf(stderr, "%s: error: invalid ease", filepath);
	    exit(1);
	}
	if (!sv_parse_char(&sv, '\n')) return false;

	da_push(deck, card);
    }

    return true;
}

void sb_append_quoted_sv(String_Builder *sb, String_View sv) {
    da_push(sb, '"');

    for (size_t i = 0; i < sv.count; i++) {
	switch (sv.data[i]) {
	case '\\': sb_appendf(sb, "\\\\"); break;
	case '"': sb_appendf(sb, "\\\""); break;
	case '\n': sb_appendf(sb, "\\n"); break;
	case '\t': sb_appendf(sb, "\\t"); break;
	case '\0': sb_appendf(sb, "\\0"); break;
	default: da_push(sb, sv.data[i]); break;
	}
    }

    da_push(sb, '"');
}

void save_deck(Deck deck, const char *filepath) {
    FILE *fp = fopen(filepath, "wb");
    String_Builder sb = {};

    fprintf(fp, "front,back,due,interval,ease\n");

    for (size_t i = 0; i < deck.count; i++) {
	Card *card = deck.data[i];

	sb_append_quoted_sv(&sb, card->front);
	fprintf(fp, SV_FMT",", SV_ARG(sb));
	sb.count = 0;

	sb_append_quoted_sv(&sb, card->back);
	fprintf(fp, SV_FMT",", SV_ARG(sb));
	sb.count = 0;

	fprintf(fp, "%zu-%zu-%zu,", card->due.year, card->due.month, card->due.day);
	fprintf(fp, "%zu,", card->interval);
	fprintf(fp, "%.2f\n", card->ease);
    }

    fclose(fp);
}

Reviews reviews_from_deck(Deck deck) {
    Reviews reviews = {};

    for (size_t i = 0; i < deck.count; i++) {
	Card *card = deck.data[i];

	if (date_cmp(card->due, current_date()) <= 0) {
	    da_enqueue(&reviews, card);
	}
    }

    // No dequeues have happened yet so we can sort from the beggining of the array
    qsort(reviews.data, reviews.count, sizeof(Card), card_cmp_by_due);

    return reviews;
}

int main() {
    const char *filepath = "deck.csv";
    Deck deck = {};

    printf("Loading deck\n");
    if (!load_deck(&deck, filepath)) {
	fprintf(stderr, "ERROR: Invalid deck file\n");
	exit(1);
    }
    Reviews reviews = reviews_from_deck(deck);

    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(800, 600, "Spaced Repetition System");
    float fontSize = 52.0;

    String_Builder sb = {};
    sb_read_file(&sb, filepath);
    int num_codepoints;
    int* codepoints = LoadCodepoints(sb.data, &num_codepoints); // TODO: remove duplicates
    Font font = LoadFontEx("./assets/SarasaTermJ-Regular.ttf", fontSize, codepoints, num_codepoints);

    bool card_front = true;

    while (!WindowShouldClose()) {
	BeginDrawing();
	ClearBackground(BLACK);

	Card *card = reviews.data[reviews.front];
	DrawTextEx(font, TextFormat("Remaining: %zu\nEase: %0.2f", reviews.count, card->ease), (Vector2) { 10, 10 }, fontSize, 1.0, WHITE);

	if (card_front && IsKeyPressed(KEY_SPACE)) {
	    card_front = false;
	}
	if (!card_front && IsKeyPressed(KEY_ONE)) {
	    if (card->interval > 1) card->ease = card->ease > 2.0 ? card->ease / 2.0 : 1.0;
	    card->interval = 1;
	    card->due = date_add_interval(current_date(), card->interval);

	    card_front = true;
	    (void)da_dequeue(&reviews);
	    da_enqueue(&reviews, card);
	    if (reviews.count == 0) break;
	}
	if (!card_front && IsKeyPressed(KEY_TWO)) {
	    card->ease += 0.5/card->ease;
	    card->interval *= card->ease;
	    card->due = date_add_interval(current_date(), card->interval);

	    (void)da_dequeue(&reviews);
	    card_front = true;
	    if (reviews.count == 0) break;
	}

	const char *text = card_front ? card->front.data : card->back.data;
	Vector2 textSize = MeasureTextEx(font, text, fontSize, 1.0);
	Vector2 textPos = (Vector2) { .x = GetRenderWidth() / 2 - textSize.x / 2, .y = 100 };
	DrawTextEx(font, text, textPos, fontSize, 1.0, WHITE);

	EndDrawing();
    }
    save_deck(deck, filepath);

    CloseWindow();
}
