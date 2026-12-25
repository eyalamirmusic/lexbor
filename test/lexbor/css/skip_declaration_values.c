/*
 * Copyright (C) 2026 Alexander Borisov
 *
 * Author: Eyal Amir
 */

#include <unit/test.h>

#include <lexbor/css/css.h>


#define INPUT(str) {(lxb_char_t *) str, sizeof(str) - 1}


typedef struct {
    size_t declarations;
    size_t nameless;
    size_t custom;
    size_t important;
}
counts_t;


static const lexbor_str_t declaration_lists[] = {
    INPUT(""),
    INPUT("color: red"),
    INPUT("color: red;"),
    INPUT("color:red ; width : 1px  ;"),
    INPUT("color:"),
    INPUT("color: ;width:1px"),
    INPUT("--a:;--b: ;--c:{};--d"),
    INPUT("--a: {x: y; z: w} ; color: red"),
    INPUT("color: red!important;width:1px ! important ;height: 1px !important"),
    INPUT("color: !important; --a: !important; --b:!important"),
    INPUT("color: red !important 1px; color: red !importan; color: red !"),
    INPUT("color: a!important!important; color: red !important !important"),
    INPUT("--a: (x !important); --b: x !important /* y */ ; --c: 1 /* z */"),
    INPUT("nonsense: 1 2 3; color: 12px red; width: a(b;c) d; height: 1px"),
    INPUT("color red; width: 1px; 12: 3; height: 1px; .a: b; order: 1"),
    INPUT("color: rgb(1, 2; width: 1px"),
    INPUT("color: rgb(1, 2] ; ) ; width: 1px"),
    INPUT("color: red); width: 1px]; height: 1px}; order: 1"),
    INPUT("color: \"abc"),
    INPUT("color: \"abc\n; width: 1px"),
    INPUT("color: url(abc"),
    INPUT("color: url(a b); width: 1px"),
    INPUT("@media all { color: red } width: 1px"),
    INPUT("color: red /* unclosed"),
    INPUT("C\\6f lor: red; \\--a: b")
};

static const lexbor_str_t stylesheets[] = {
    INPUT("a { color: red; width: 1px }"),
    INPUT("a { color: red; width: 1px !important }"),
    INPUT("a { color: red; b { width: 1px } height: 2px }"),
    INPUT("a { color: red; b:hover { width: 1px } height: 2px }"),
    INPUT("a { b:hover { width: 1px; } height: 2px } c { order: 1 }"),
    INPUT("a { --x: { a: b } ; color: red } c { order: 1 }"),
    INPUT("a { color: rgb(1, 2 } b { width: 1px } ) } c { order: 1 }"),
    INPUT("a { color: rgb(1, 2; width: 1px"),
    INPUT("a { --x: [ } b { color: red }"),
    INPUT("a { color: \"x } b { width: 1px }"),
    INPUT("a { color: red } } b { width: 1px } c { order: 1 }"),
    INPUT("a:::b { color: red; width: x } c { order: 1 }"),
    INPUT("a { color red; width: 1px } c { order: 1 }"),
    INPUT("a { color: red;; ; width: 1px; } c { }"),
    INPUT("@media all { a { color: red } width: 1px; b { order: 1 } }"),
    INPUT("@font-face { font-family: x; src: url(a) format(\"b\") }"),
    INPUT("@keyframes k { 0% { color: red } to { --x: ; order: 1 } }"),
    INPUT("@media all { a { color: red")
};

static const char *pieces[] = {
    "a", "color", "width", "--x", "nonsense", ":", ":", ":", ";", ";", ";",
    "{", "{", "}", "}", "(", ")", "[", "]", "rgb(", "calc(", "url(x)", "url(",
    "url(a b)", "red", "1px", "50%", "0", "#fff", "+", ",", "/", "!",
    "!important", " ! important ", "important", " ", " ", " ", "\n",
    "/* c */", "/*", "\"s\"", "\"", "'", "@media all", "@x", "\\6f ", "\\",
    ".b", "&", "a:hover", "a { color: red }", "color: red;", "--y: ;",
    "margin: 1px auto", "font-family: x, y", "inherit"
};


static bool
same_rule(const lxb_css_rule_t *full, const lxb_css_rule_t *skipped,
          counts_t *counts);


static bool
same_declaration(const lxb_css_rule_declaration_t *full,
                 const lxb_css_rule_declaration_t *skipped, counts_t *counts)
{
    uintptr_t type;

    if (memcmp(&full->offset, &skipped->offset, sizeof(full->offset)) != 0
        || full->important != skipped->important
        || skipped->u.user != NULL)
    {
        return false;
    }

    type = full->type;

    if (type == LXB_CSS_PROPERTY__UNDEF) {
        type = full->u.undef->type;
    }

    counts->declarations++;
    counts->nameless += (skipped->type == LXB_CSS_PROPERTY__UNDEF);
    counts->custom += (skipped->type == LXB_CSS_PROPERTY__CUSTOM);
    counts->important += skipped->important;

    return type == skipped->type;
}

static bool
same_chain(const lxb_css_rule_t *full, const lxb_css_rule_t *skipped,
           counts_t *counts)
{
    while (full != NULL && skipped != NULL) {
        if (!same_rule(full, skipped, counts)) {
            return false;
        }

        full = full->next;
        skipped = skipped->next;
    }

    return full == NULL && skipped == NULL;
}

static bool
same_block(const lxb_css_rule_declaration_list_t *full_declarations,
           const lxb_css_rule_declaration_list_t *skipped_declarations,
           const lxb_css_rule_list_t *full_child,
           const lxb_css_rule_list_t *skipped_child, counts_t *counts)
{
    return same_rule(lxb_css_rule(full_declarations),
                     lxb_css_rule(skipped_declarations), counts)
           && same_rule(lxb_css_rule(full_child),
                        lxb_css_rule(skipped_child), counts);
}

static const lxb_css_rule_t *
block_of_at_rule(const lxb_css_rule_at_t *at)
{
    switch (at->type) {
        case LXB_CSS_AT_RULE__UNDEF:
            return lxb_css_rule(at->u.undef->block);
        case LXB_CSS_AT_RULE__CUSTOM:
            return lxb_css_rule(at->u.custom->block);
        case LXB_CSS_AT_RULE_FONT_FACE:
            return lxb_css_rule(at->u.font_face->block);
        case LXB_CSS_AT_RULE_MEDIA:
            return lxb_css_rule(at->u.media->block);
        default:
            return NULL;
    }
}

static bool
same_rule(const lxb_css_rule_t *full, const lxb_css_rule_t *skipped,
          counts_t *counts)
{
    const lxb_css_rule_at_t *full_at, *skipped_at;
    const lxb_css_rule_style_t *full_style, *skipped_style;
    const lxb_css_rule_bad_style_t *full_bad, *skipped_bad;

    if (full == NULL || skipped == NULL) {
        return full == skipped;
    }

    if (full->type != skipped->type) {
        return false;
    }

    switch (full->type) {
        case LXB_CSS_RULE_LIST:
            return same_chain(lxb_css_rule_list(full)->first,
                              lxb_css_rule_list(skipped)->first, counts);

        case LXB_CSS_RULE_DECLARATION_LIST:
            return lxb_css_rule_declaration_list(full)->count
                       == lxb_css_rule_declaration_list(skipped)->count
                   && same_chain(lxb_css_rule_declaration_list(full)->first,
                                 lxb_css_rule_declaration_list(skipped)->first,
                                 counts);

        case LXB_CSS_RULE_DECLARATION:
            return same_declaration(lxb_css_rule_declaration(full),
                                    lxb_css_rule_declaration(skipped), counts);

        case LXB_CSS_RULE_STYLE:
            full_style = lxb_css_rule_style(full);
            skipped_style = lxb_css_rule_style(skipped);

            return full_style->prelude_begin == skipped_style->prelude_begin
                   && full_style->prelude_end == skipped_style->prelude_end
                   && same_block(full_style->declarations,
                                 skipped_style->declarations,
                                 full_style->child, skipped_style->child,
                                 counts);

        case LXB_CSS_RULE_BAD_STYLE:
            full_bad = lxb_css_rule_bad_style(full);
            skipped_bad = lxb_css_rule_bad_style(skipped);

            return full_bad->prelude_begin == skipped_bad->prelude_begin
                   && full_bad->prelude_end == skipped_bad->prelude_end
                   && same_block(full_bad->declarations,
                                 skipped_bad->declarations,
                                 full_bad->child, skipped_bad->child, counts);

        case LXB_CSS_RULE_AT_RULE:
            full_at = lxb_css_rule_at(full);
            skipped_at = lxb_css_rule_at(skipped);

            return full_at->type == skipped_at->type
                   && full_at->name_begin == skipped_at->name_begin
                   && full_at->prelude_begin == skipped_at->prelude_begin
                   && full_at->prelude_end == skipped_at->prelude_end
                   && same_rule(block_of_at_rule(full_at),
                                block_of_at_rule(skipped_at), counts);

        default:
            return true;
    }
}

static lxb_css_parser_t *
create_parser(bool skip)
{
    lxb_status_t status;
    lxb_css_parser_t *parser;

    parser = lxb_css_parser_create();
    status = lxb_css_parser_init(parser, NULL);
    if (status != LXB_STATUS_OK) {
        TEST_FAILURE("Failed to create a parser");
    }

    lxb_css_parser_skip_declaration_values_set(parser, skip);

    return parser;
}

static bool
same_stylesheet(const lexbor_str_t *input, counts_t *counts)
{
    bool same;
    lxb_status_t status[2];
    lxb_css_parser_t *parsers[2];
    lxb_css_stylesheet_t *sheets[2];

    for (size_t i = 0; i < 2; i++) {
        parsers[i] = create_parser(i == 1);
        sheets[i] = lxb_css_stylesheet_create(NULL);
        status[i] = lxb_css_stylesheet_parse(sheets[i], parsers[i],
                                             input->data, input->length);
    }

    same = status[0] == status[1]
           && same_rule(sheets[0]->root, sheets[1]->root, counts);

    for (size_t i = 0; i < 2; i++) {
        (void) lxb_css_parser_destroy(parsers[i], true);
        (void) lxb_css_stylesheet_destroy(sheets[i], true);
    }

    return same;
}

static bool
same_declaration_list(const lexbor_str_t *input, counts_t *counts)
{
    bool same;
    lxb_status_t status;
    lxb_css_memory_t *memory[2];
    lxb_css_parser_t *parsers[2];
    lxb_css_rule_declaration_list_t *lists[2];

    for (size_t i = 0; i < 2; i++) {
        parsers[i] = create_parser(i == 1);
        memory[i] = lxb_css_memory_create();
        status = lxb_css_memory_init(memory[i], 128);
        if (status != LXB_STATUS_OK) {
            TEST_FAILURE("Failed to create memory");
        }

        lxb_css_parser_memory_set(parsers[i], memory[i]);
        lists[i] = lxb_css_declaration_list_parse(parsers[i], input->data,
                                                  input->length);
    }

    same = same_rule(lxb_css_rule(lists[0]), lxb_css_rule(lists[1]), counts);

    for (size_t i = 0; i < 2; i++) {
        if (lists[i] != NULL) {
            (void) lxb_css_rule_declaration_list_destroy(lists[i], true);
        }

        (void) lxb_css_parser_destroy(parsers[i], true);
        (void) lxb_css_memory_destroy(memory[i], true);
    }

    return same;
}

static uint32_t
next_random(uint32_t *state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;

    return *state;
}

static lxb_status_t
ignore_cb(const lxb_char_t *data, size_t len, void *ctx)
{
    return LXB_STATUS_OK;
}

TEST_BEGIN(written_declaration_lists)
{
    counts_t counts = {0};

    for (size_t i = 0; i < sizeof(declaration_lists) / sizeof(lexbor_str_t); i++) {
        if (!same_declaration_list(&declaration_lists[i], &counts)) {
            TEST_FAILURE("Differs: %s", declaration_lists[i].data);
        }
    }

    test_ne(counts.nameless, 0UL);
    test_ne(counts.custom, 0UL);
    test_ne(counts.important, 0UL);
}
TEST_END

TEST_BEGIN(written_stylesheets)
{
    counts_t counts = {0};

    for (size_t i = 0; i < sizeof(stylesheets) / sizeof(lexbor_str_t); i++) {
        if (!same_stylesheet(&stylesheets[i], &counts)) {
            TEST_FAILURE("Differs: %s", stylesheets[i].data);
        }
    }

    test_ne(counts.declarations, 0UL);
}
TEST_END

TEST_BEGIN(generated)
{
    size_t length, count;
    lexbor_str_t input;
    lxb_char_t data[1024];
    const char *piece;
    counts_t counts = {0};
    uint32_t random = 2463534242U;

    for (size_t i = 0; i < 20000; i++) {
        length = 0;
        count = next_random(&random) % 40;

        while (count-- != 0) {
            piece = pieces[next_random(&random)
                           % (sizeof(pieces) / sizeof(pieces[0]))];

            memcpy(&data[length], piece, strlen(piece));
            length += strlen(piece);
        }

        data[length] = 0x00;

        input.data = data;
        input.length = length;

        if (!same_stylesheet(&input, &counts)) {
            TEST_FAILURE("Differs: %s", data);
        }
    }

    test_ne(counts.custom, 0UL);
    test_ne(counts.important, 0UL);
}
TEST_END

/* Without the mode, lxb_css_declaration_list_parse() never returns from this. */
TEST_BEGIN(nameless_after_an_empty_value)
{
    lxb_status_t status;
    lxb_css_rule_declaration_list_t *list;
    lxb_css_parser_t *parser = create_parser(true);
    lxb_css_memory_t *memory = lxb_css_memory_create();

    static const lexbor_str_t input = INPUT("color:;*zoom:1;order:1");

    status = lxb_css_memory_init(memory, 128);
    test_eq(status, LXB_STATUS_OK);

    lxb_css_parser_memory_set(parser, memory);

    list = lxb_css_declaration_list_parse(parser, input.data, input.length);
    test_ne(list, NULL);
    test_eq(list->count, 3UL);

    (void) lxb_css_rule_declaration_list_destroy(list, true);
    (void) lxb_css_parser_destroy(parser, true);
    (void) lxb_css_memory_destroy(memory, true);
}
TEST_END

TEST_BEGIN(serialize_is_refused)
{
    lxb_status_t status;
    lxb_css_parser_t *parser = create_parser(true);
    lxb_css_stylesheet_t *sst = lxb_css_stylesheet_create(NULL);

    status = lxb_css_stylesheet_parse(sst, parser, stylesheets[0].data,
                                      stylesheets[0].length);
    test_eq(status, LXB_STATUS_OK);

    status = lxb_css_rule_serialize(sst->root, ignore_cb, NULL);
    test_eq(status, LXB_STATUS_ERROR_OBJECT_IS_NULL);

    (void) lxb_css_parser_destroy(parser, true);
    (void) lxb_css_stylesheet_destroy(sst, true);
}
TEST_END

int
main(int argc, const char * argv[])
{
    TEST_INIT();

    TEST_ADD(written_declaration_lists);
    TEST_ADD(written_stylesheets);
    TEST_ADD(generated);
    TEST_ADD(nameless_after_an_empty_value);
    TEST_ADD(serialize_is_refused);

    TEST_RUN("lexbor/css/skip_declaration_values");
    TEST_RELEASE();
}
