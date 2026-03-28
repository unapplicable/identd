#include "identd.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) void test_##name(void)
#define RUN_TEST(name) do { \
    printf("Running %s... ", #name); \
    tests_run++; \
    test_##name(); \
    printf("PASSED\n"); \
    tests_passed++; \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED: %s\n", #cond); \
        return; \
    } \
} while(0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("FAILED: %s != %s (%ld != %ld)\n", #a, #b, (long)(a), (long)(b)); \
        return; \
    } \
} while(0)

#define ASSERT_STR_EQ(a, b) do { \
    if (strcmp((a), (b)) != 0) { \
        printf("FAILED: \"%s\" != \"%s\"\n", (a), (b)); \
        return; \
    } \
} while(0)

TEST(parse_ident_valid) {
    unsigned short server_port, client_port;
    int result = parse_ident_request("113,12345\n", 11, &server_port, &client_port);
    ASSERT_EQ(result, 0);
    ASSERT_EQ(server_port, 113);
    ASSERT_EQ(client_port, 12345);
}

TEST(parse_ident_with_cr) {
    unsigned short server_port, client_port;
    int result = parse_ident_request("80,443\r\n", 8, &server_port, &client_port);
    ASSERT_EQ(result, 0);
    ASSERT_EQ(server_port, 80);
    ASSERT_EQ(client_port, 443);
}

TEST(parse_ident_invalid_no_comma) {
    unsigned short server_port, client_port;
    int result = parse_ident_request("11312345\n", 10, &server_port, &client_port);
    ASSERT_EQ(result, -1);
}

TEST(parse_ident_invalid_port) {
    unsigned short server_port, client_port;
    int result = parse_ident_request("0,12345\n", 9, &server_port, &client_port);
    ASSERT_EQ(result, -1);
}

TEST(parse_ident_invalid_port2) {
    unsigned short server_port, client_port;
    int result = parse_ident_request("113,99999\n", 11, &server_port, &client_port);
    ASSERT_EQ(result, -1);
}

TEST(parse_ident_invalid_chars) {
    unsigned short server_port, client_port;
    int result = parse_ident_request("abc,123\n", 8, &server_port, &client_port);
    ASSERT_EQ(result, -1);
}

TEST(parse_ident_empty) {
    unsigned short server_port, client_port;
    int result = parse_ident_request("", 0, &server_port, &client_port);
    ASSERT_EQ(result, -1);
}

TEST(build_response_valid) {
    char buffer[BUFFER_SIZE];
    int len = build_ident_response(buffer, sizeof(buffer), 113, 12345, "testuser", 8);
    ASSERT(len > 0);
    ASSERT_STR_EQ(buffer, "113,12345:USERID:UNIX:testuser\r\n");
}

TEST(build_response_default_username_len) {
    char buffer[BUFFER_SIZE];
    int len = build_ident_response(buffer, sizeof(buffer), 80, 443, "bob", 0);
    ASSERT(len > 0);
    ASSERT_STR_EQ(buffer, "80,443:USERID:UNIX:bob\r\n");
}

TEST(build_response_null_buffer) {
    int len = build_ident_response(NULL, 0, 113, 12345, "user", 4);
    ASSERT_EQ(len, -1);
}

TEST(build_response_null_username) {
    char buffer[BUFFER_SIZE];
    int len = build_ident_response(buffer, sizeof(buffer), 113, 12345, NULL, 4);
    ASSERT_EQ(len, -1);
}

TEST(build_response_small_buffer) {
    char buffer[10];
    int len = build_ident_response(buffer, sizeof(buffer), 113, 12345, "verylongusername", 16);
    ASSERT_EQ(len, -1);
}

TEST(config_struct) {
    IdentdConfig config = {0};
    config.username = "myuser";
    config.username_len = 6;
    config.port = 113;
    config.ips[0] = "127.0.0.1";
    config.ip_count = 1;

    ASSERT_STR_EQ(config.username, "myuser");
    ASSERT_EQ(config.username_len, 6);
    ASSERT_EQ(config.port, 113);
    ASSERT_EQ(config.ip_count, 1);
}

int main(void) {
    printf("=== Identd Unit Tests ===\n\n");

    RUN_TEST(parse_ident_valid);
    RUN_TEST(parse_ident_with_cr);
    RUN_TEST(parse_ident_invalid_no_comma);
    RUN_TEST(parse_ident_invalid_port);
    RUN_TEST(parse_ident_invalid_port2);
    RUN_TEST(parse_ident_invalid_chars);
    RUN_TEST(parse_ident_empty);
    RUN_TEST(build_response_valid);
    RUN_TEST(build_response_default_username_len);
    RUN_TEST(build_response_null_buffer);
    RUN_TEST(build_response_null_username);
    RUN_TEST(build_response_small_buffer);
    RUN_TEST(config_struct);

    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    return tests_passed == tests_run ? 0 : 1;
}
