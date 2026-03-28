#define CATCH_CONFIG_MAIN
#include <catch2/catch_all.hpp>
#include "identd.hpp"

using namespace identd;

TEST_CASE("trim", "[utils]") {
    CHECK(trim("") == "");
    CHECK(trim("  ") == "");
    CHECK(trim("\r\n") == "");
    CHECK(trim("  hello  ") == "hello");
    CHECK(trim("hello\r\n") == "hello");
    CHECK(trim("\t\ntest\n\t") == "test");
}

TEST_CASE("parsePortNumbers valid", "[parsing]") {
    auto result = parsePortNumbers("113,12345");
    CHECK(result.first == 113);
    CHECK(result.second == 12345);

    result = parsePortNumbers("80,443");
    CHECK(result.first == 80);
    CHECK(result.second == 443);

    result = parsePortNumbers("  22 , 33333 ");
    CHECK(result.first == 22);
    CHECK(result.second == 33333);
}

TEST_CASE("parsePortNumbers with newlines", "[parsing]") {
    auto result = parsePortNumbers("113,12345\n");
    CHECK(result.first == 113);
    CHECK(result.second == 12345);

    result = parsePortNumbers("80,443\r\n");
    CHECK(result.first == 80);
    CHECK(result.second == 443);
}

TEST_CASE("parsePortNumbers invalid", "[parsing]") {
    CHECK_THROWS(parsePortNumbers("abc,123"));
    CHECK_THROWS(parsePortNumbers("113,abc"));
    CHECK_THROWS(parsePortNumbers("0,12345"));
    CHECK_THROWS(parsePortNumbers("113,99999"));
    CHECK_THROWS(parsePortNumbers("11312345"));
    CHECK_THROWS(parsePortNumbers(""));
    CHECK_THROWS(parsePortNumbers(",12345"));
    CHECK_THROWS(parsePortNumbers("113,"));
}

TEST_CASE("parseRequest valid", "[identd]") {
    IdentRequest req = parseRequest("113,12345\n");
    CHECK(req.server_port == 113);
    CHECK(req.client_port == 12345);
}

TEST_CASE("parseRequest with crlf", "[identd]") {
    IdentRequest req = parseRequest("80,443\r\n");
    CHECK(req.server_port == 80);
    CHECK(req.client_port == 443);
}

TEST_CASE("parseRequest invalid", "[identd]") {
    CHECK_THROWS(parseRequest(""));
    CHECK_THROWS(parseRequest("invalid"));
    CHECK_THROWS(parseRequest("0,12345"));
    CHECK_THROWS(parseRequest("113,0"));
}

TEST_CASE("buildResponse", "[identd]") {
    IdentRequest req{113, 12345};
    std::string response = buildResponse(req, "testuser");
    CHECK(response == "113,12345:USERID:UNIX:testuser\r\n");

    req = {80, 443};
    response = buildResponse(req, "bob");
    CHECK(response == "80,443:USERID:UNIX:bob\r\n");
}

TEST_CASE("Identd config validation", "[identd]") {
    CHECK_THROWS(Identd(Config{}));
    
    Config emptyUserConfig;
    emptyUserConfig.ips.push_back("127.0.0.1");
    CHECK_THROWS(Identd(emptyUserConfig));

    Config validConfig;
    validConfig.username = "myuser";
    validConfig.ips.push_back("127.0.0.1");
    CHECK_NOTHROW(Identd(validConfig));

    Config validConfigPort;
    validConfigPort.username = "user";
    validConfigPort.ips.push_back("127.0.0.1");
    validConfigPort.port = 1113;
    CHECK_NOTHROW(Identd(validConfigPort));
}
