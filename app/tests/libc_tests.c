/* TinyKernel - C library and list tests */
#include <lib/unittest.h>
#include <tk/list.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

TEST(libc, string) {
    char buf[32];

    EXPECT_EQ(strlen(""), 0);
    EXPECT_EQ(strlen("tiny"), 4);
    EXPECT_EQ(strnlen("kernel", 3), 3);
    EXPECT_EQ(strcmp("abc", "abc"), 0);
    EXPECT_LT(strcmp("abc", "abd"), 0);
    EXPECT_GT(strcmp("b", "a"), 0);
    EXPECT_EQ(strncmp("abcX", "abcY", 3), 0);
    EXPECT_EQ(strcasecmp("TiNy", "tiny"), 0);

    EXPECT_EQ(strlcpy(buf, "hello", sizeof(buf)), 5);
    EXPECT_EQ(strcmp(buf, "hello"), 0);
    EXPECT_EQ(strlcpy(buf, "0123456789", 4), 10);
    EXPECT_EQ(strcmp(buf, "012"), 0);
    strlcpy(buf, "foo", sizeof(buf));
    EXPECT_EQ(strlcat(buf, "bar", sizeof(buf)), 6);
    EXPECT_EQ(strcmp(buf, "foobar"), 0);

    EXPECT_TRUE(strchr("hello", 'l') != NULL);
    EXPECT_EQ(strchr("hello", 'l') - "hello" == 2, 1);
    EXPECT_TRUE(strrchr("hello", 'z') == NULL);
    EXPECT_TRUE(strstr("the quick brown fox", "brown") != NULL);
    EXPECT_TRUE(strstr("the quick brown fox", "red") == NULL);

    char tok[] = "a, b,,c";
    char *save;
    EXPECT_EQ(strcmp(strtok_r(tok, ", ", &save), "a"), 0);
    EXPECT_EQ(strcmp(strtok_r(NULL, ", ", &save), "b"), 0);
    EXPECT_EQ(strcmp(strtok_r(NULL, ", ", &save), "c"), 0);
    EXPECT_TRUE(strtok_r(NULL, ", ", &save) == NULL);
    EXPECT_TRUE(isdigit('7') && !isdigit('a') && isspace('\t') && toupper('q') == 'Q');
}

TEST(libc, mem) {
    unsigned char a[67], b[67];

    /* every alignment/length combination around a word boundary */
    for (size_t off = 0; off < 9; off++) {
        for (size_t len = 0; len < 40; len++) {
            memset(a, 0xAA, sizeof(a));
            memset(a + off, 0x55, len);
            for (size_t i = 0; i < sizeof(a); i++) {
                unsigned char want = (i >= off && i < off + len) ? 0x55 : 0xAA;
                if (a[i] != want) {
                    EXPECT_EQ(a[i], want);
                    return;
                }
            }
        }
    }
    for (size_t i = 0; i < sizeof(a); i++)
        a[i] = (unsigned char)i;
    for (size_t soff = 0; soff < 5; soff++) {
        for (size_t doff = 0; doff < 5; doff++) {
            memset(b, 0, sizeof(b));
            memcpy(b + doff, a + soff, 50);
            EXPECT_EQ(memcmp(b + doff, a + soff, 50), 0);
        }
    }
    /* overlapping moves in both directions */
    memmove(a + 5, a, 40);
    for (int i = 0; i < 40; i++)
        EXPECT_EQ(a[5 + i], i);
    for (size_t i = 0; i < sizeof(a); i++)
        a[i] = (unsigned char)i;
    memmove(a, a + 5, 40);
    for (int i = 0; i < 40; i++)
        EXPECT_EQ(a[i], i + 5);
    EXPECT_TRUE(memchr(a, 44, sizeof(a)) == a + 39);
    EXPECT_NE(memcmp("abc", "abd", 3), 0);
}

static void check_fmt(const char *want, const char *fmt, ...) __PRINTFLIKE(2, 3);
static void check_fmt(const char *want, const char *fmt, ...) {
    char buf[64];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (strcmp(buf, want) || n != (int)strlen(want)) {
        printf("    printf: want \"%s\" got \"%s\" (ret %d)\n", want, buf, n);
        EXPECT_TRUE(!"printf mismatch");
    }
}

TEST(libc, printf) {
    check_fmt("hello", "hello");
    check_fmt("42", "%d", 42);
    check_fmt("-42", "%d", -42);
    check_fmt("   42", "%5d", 42);
    check_fmt("42   |", "%-5d|", 42);
    check_fmt("00042", "%05d", 42);
    check_fmt("-0042", "%05d", -42);
    check_fmt("+42", "%+d", 42);
    check_fmt("  007", "%5.3d", 7);
    check_fmt("ff", "%x", 255);
    check_fmt("0XFF", "%#X", 255);
    check_fmt("0x00ff", "%#06x", 255);
    check_fmt("777", "%o", 0777);
    check_fmt("4294967295", "%u", 4294967295u);
    check_fmt("-2147483648", "%d", INT_MIN);
    check_fmt("18446744073709551615", "%llu", 18446744073709551615ull);
    check_fmt("-9223372036854775807", "%lld", -9223372036854775807ll);
    check_fmt("deadbeefcafef00d", "%llx", 0xdeadbeefcafef00dull);
    check_fmt("123456", "%zu", (size_t)123456);
    check_fmt("-5", "%hhd", (signed char)-5);
    check_fmt("x", "%c", 'x');
    check_fmt("str", "%s", "str");
    check_fmt("  str", "%5s", "str");
    check_fmt("str  |", "%-5s|", "str");
    check_fmt("st", "%.2s", "str");
    char *volatile null_str = NULL;
    check_fmt("<null>", "%s", null_str);
    check_fmt("100%", "%d%%", 100);
    check_fmt("0x1000", "%p", (void *)0x1000);
    check_fmt("  7", "%*d", 3, 7);

    /* truncation: always terminated, returns the untruncated length */
    char small[8];
    EXPECT_EQ(snprintf(small, sizeof(small), "%s", "0123456789"), 10);
    EXPECT_EQ(strcmp(small, "0123456"), 0);
}

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

TEST(libc, stdlib) {
    char *end;

    EXPECT_EQ(atoi("  -123"), -123);
    EXPECT_EQ(strtoul("0x1f", NULL, 0), 31);
    EXPECT_EQ(strtoul("0b101", NULL, 0), 5);
    EXPECT_EQ(strtoul("017", NULL, 0), 15);
    EXPECT_EQ(strtol("-ff", NULL, 16), -255);
    EXPECT_EQ(strtoul("12abc", &end, 10), 12);
    EXPECT_EQ(*end, 'a');
    EXPECT_TRUE(strtoull("0xffffffffffffffff", NULL, 0) == 0xffffffffffffffffull);
    EXPECT_TRUE(strtoull("99999999999999999999999", NULL, 10) == ULLONG_MAX);
    EXPECT_TRUE(strtoll("-9223372036854775808", NULL, 10) == LLONG_MIN);

    int v[64];
    unsigned seed = 42;
    for (int i = 0; i < 64; i++)
        v[i] = rand_r(&seed) % 1000;
    qsort(v, 64, sizeof(int), cmp_int);
    for (int i = 1; i < 64; i++)
        EXPECT_LE(v[i - 1], v[i]);
    int key = v[17];
    int *found = bsearch(&key, v, 64, sizeof(int), cmp_int);
    EXPECT_TRUE(found && *found == key);
}

/* 64-bit arithmetic exercises the compiler runtime helpers on 32-bit targets */
TEST(libc, math64) {
    volatile uint64_t a = 0x123456789abcdefull, b = 1000003;
    EXPECT_TRUE(a / b == 81985283260ull);
    EXPECT_TRUE(a % b == 637115ull);
    EXPECT_TRUE(((a >> 24) * b) / b == (a >> 24));
    volatile int64_t c = -1000000007ll * 1000;
    EXPECT_TRUE(c / 1000 == -1000000007ll);
    EXPECT_TRUE((a >> 13) << 13 == (a & ~0x1fffull));
    EXPECT_TRUE((a / b) * b + a % b == a);
}

struct item {
    int value;
    struct list_node node;
};

TEST(util, list) {
    struct list_node list = LIST_INITIAL_VALUE(list);
    struct item items[5];
    struct item *it, *tmp;

    EXPECT_TRUE(list_is_empty(&list));
    for (int i = 0; i < 5; i++) {
        items[i].value = i;
        list_clear_node(&items[i].node);
        EXPECT_FALSE(list_in_list(&items[i].node));
        list_add_tail(&list, &items[i].node);
    }
    EXPECT_EQ(list_length(&list), 5);
    int expect = 0;
    list_for_every_entry(&list, it, struct item, node)
        EXPECT_EQ(it->value, expect++);

    list_delete(&items[2].node);
    EXPECT_FALSE(list_in_list(&items[2].node));
    list_add_head(&list, &items[2].node);
    EXPECT_EQ(list_peek_head_type(&list, struct item, node)->value, 2);
    EXPECT_EQ(containerof(list_peek_tail(&list), struct item, node)->value, 4);

    list_for_every_entry_safe(&list, it, tmp, struct item, node) {
        if (it->value & 1)
            list_delete(&it->node);
    }
    EXPECT_EQ(list_length(&list), 3);
    while (list_remove_head(&list))
        ;
    EXPECT_TRUE(list_is_empty(&list));
}
