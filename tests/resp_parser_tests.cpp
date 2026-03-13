#include <string>

#include "mini_redis/protocol/resp_parser.h"
#include "test_framework.h"

TEST(RespParserHandlesPartialArrayFrames) {
    mini_redis::protocol::RespParser parser;
    parser.append("*2\r\n$4\r\nPI");
    EXPECT_FALSE(parser.next().has_value());

    parser.append("NG\r\n$4\r\nPONG\r\n");
    const auto frame = parser.next();
    EXPECT_TRUE(frame.has_value());
    EXPECT_EQ(frame->type, mini_redis::protocol::RespType::Array);
    EXPECT_EQ(frame->array_values.size(), static_cast<std::size_t>(2));
    EXPECT_EQ(frame->array_values[0].string_value, std::string("PING"));
    EXPECT_EQ(frame->array_values[1].string_value, std::string("PONG"));
}

TEST(RespParserHandlesBulkAndIntegerResponses) {
    mini_redis::protocol::RespParser parser;
    parser.append("$5\r\nhello\r\n:42\r\n");

    const auto bulk = parser.next();
    EXPECT_TRUE(bulk.has_value());
    EXPECT_EQ(bulk->type, mini_redis::protocol::RespType::BulkString);
    EXPECT_EQ(bulk->string_value, std::string("hello"));

    const auto integer = parser.next();
    EXPECT_TRUE(integer.has_value());
    EXPECT_EQ(integer->type, mini_redis::protocol::RespType::Integer);
    EXPECT_EQ(integer->integer_value, 42);
}
