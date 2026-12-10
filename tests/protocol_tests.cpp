#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include <netchat/length-prefixed-protocol.hpp>

using namespace netchat;


static std::string packed(const std::string &payload)
{
    std::string wire;
    packaging_prefix_proto(payload.data(), wire, static_cast<uint32_t>(payload.size()));
    return wire;
}


TEST(ParseMessage, SingleMessage)
{
    std::string buf = packed("hello");
    std::string out;

    ASSERT_TRUE(parse_message(buf, out));
    EXPECT_EQ(out, "hello");
    EXPECT_TRUE(buf.empty());
}


TEST(ParseMessage, TwoGluedMessages)
{
    std::string buf = packed("first") + packed("second");
    std::string out;

    ASSERT_TRUE(parse_message(buf, out));
    EXPECT_EQ(out, "first");

    ASSERT_TRUE(parse_message(buf, out));
    EXPECT_EQ(out, "second");
    EXPECT_TRUE(buf.empty());
}


TEST(ParseMessage, PartialMessageWaitsForRest)
{
    std::string full = packed("hello, world");
    std::string buf(full.begin(), full.begin() + static_cast<std::ptrdiff_t>(full.size()) / 2);

    std::string out;
    ASSERT_TRUE(parse_message(buf, out));   // половина — должно дождаться остатка
    EXPECT_TRUE(out.empty());

    buf.append(full.begin() + static_cast<std::ptrdiff_t>(full.size()) / 2, full.end());
    ASSERT_TRUE(parse_message(buf, out));
    EXPECT_EQ(out, "hello, world");
    EXPECT_TRUE(buf.empty());
}


TEST(ParseMessage, BogusLengthFails)
{
    std::string buf("\xFF\xFF\xFF\xFF", 4);
    std::string out;

    EXPECT_FALSE(parse_message(buf, out));
}
