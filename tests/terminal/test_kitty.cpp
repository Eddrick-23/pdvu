#include <gtest/gtest.h>

#include "terminal/kitty.h"
#include "terminal/kitty_internal.h"

using namespace kitty;

size_t count_substr(const std::string& str, const std::string& substr) {
  if (substr.empty()) return 0;
  size_t count = 0, pos = 0;
  while ((pos = str.find(substr, pos)) != std::string::npos) {
    count++;
    pos += substr.length();
  }
  return count;
}

// Test base64 encoding
TEST(KittyProtocolUtils, Base64Encoding) {
  struct {
    std::string input;
    std::string expected;
  } test_cases[] = {{"Hello", "SGVsbG8="}, {"World", "V29ybGQ="}, {"", ""}, {"foo", "Zm9v"}};
  for (const auto& [input, expected] : test_cases) {
    EXPECT_EQ(kitty::detail::base64_encode(input), expected);
  }
}

// Test black pixel generation
// TODO fix since we change to block
TEST(KittyProtocolUtils, BlackPixel3x3Encoding) {
  auto concat_strings = [](const std::string& substr, int n) {
    std::string result;
    for (int i = 0; i < n; ++i) {
      result += substr;
    }
    return result;
  };
  struct TestCase {
    int opacity;
    std::string expected;  // base64 of RGBA bytes [0,0,0,alpha]
  } test_cases[] = {
      {0, concat_strings("AAAAAAAAAAAAAAAA", 3)},
      {25, concat_strings("AAAAPwAAAD8AAAA/", 3)},
      {50, concat_strings("AAAAfwAAAH8AAAB/", 3)},
      {75, concat_strings("AAAAvwAAAL8AAAC/", 3)},
      {100, concat_strings("AAAA/wAAAP8AAAD/", 3)},
  };

  for (const auto& [opacity, expected] : test_cases) {
    EXPECT_EQ(kitty::detail::b64_black_pixel_3x3(opacity), expected);
  }
}

TEST(KittyProtocol, ImageSequence_StructureAndParameters_Transmit) {
  std::string result = get_image_sequence("testpath",
                                          1,
                                          {.width = 600, .height = 800},
                                          {.width = 0, .height = 0},
                                          {.width = 0, .height = 0},
                                          transmission::shm,
                                          true);

  // Test escape characters
  EXPECT_TRUE(result.starts_with("\x1b_G"));
  EXPECT_TRUE(result.ends_with("\x1b\\"));

  // Test parameters
  EXPECT_EQ(count_substr(result, "q=2"), 2);  // terminal quiet mode
  // transmission
  EXPECT_TRUE(result.contains("a=t"));    // Action = transmit without display
  EXPECT_TRUE(result.contains("i=1"));    // id = 1
  EXPECT_TRUE(result.contains("t=s"));    // shm transmission
  EXPECT_TRUE(result.contains("f=24"));   // rgb file format
  EXPECT_TRUE(result.contains("s=600"));  // width
  EXPECT_TRUE(result.contains("v=800"));  // height
  // placement

  EXPECT_TRUE(result.contains("a=t"));  // Action = transmit without display
  EXPECT_TRUE(result.contains("i=1"));  // id = 1
  EXPECT_TRUE(result.contains("p=1"));  // placement id = 1
  EXPECT_TRUE(result.contains("C=1"));  // keep cursor position
  EXPECT_TRUE(result.contains("z="));   // z index is set
  EXPECT_TRUE(result.contains("x=0"));  // crop x offset
  EXPECT_TRUE(result.contains("y=0"));  // crop y offset
  EXPECT_TRUE(result.contains("w=0"));  // crop rect width
  EXPECT_TRUE(result.contains("h=0"));  // crop rect height
}

TEST(KittyProtocol, HighlightSequence_UsesRgba_And_PreservesPlacement) {
  const auto result = get_highlight_sqeuence("highlightfile",
                                            2,
                                            {.width = 600, .height = 800},
                                            {.width = 12, .height = 34},
                                            {.width = 200, .height = 300},
                                            transmission::tempfile,
                                            true,
                                            40,
                                            30);

  EXPECT_TRUE(result.contains("a=t"));
  EXPECT_TRUE(result.contains("t=f"));
  EXPECT_TRUE(result.contains("f=32"));
  EXPECT_TRUE(result.contains("s=600"));
  EXPECT_TRUE(result.contains("v=800"));

  EXPECT_TRUE(result.contains("a=p"));
  EXPECT_TRUE(result.contains("i=2"));
  EXPECT_TRUE(result.contains("p=2"));
  EXPECT_TRUE(result.contains("C=1"));
  EXPECT_TRUE(result.contains("x=12"));
  EXPECT_TRUE(result.contains("y=34"));
  EXPECT_TRUE(result.contains("w=200"));
  EXPECT_TRUE(result.contains("h=300"));
  EXPECT_TRUE(result.contains("c=40"));
  EXPECT_TRUE(result.contains("r=30"));
}

TEST(KittyProtocol, KittyProtocol_ImageSequence_StructureAndParameters_NoTransmit) {
  std::string result = get_image_sequence("testpath",
                                          1,
                                          {.width = 600, .height = 800},
                                          {.width = 0, .height = 0},
                                          {.width = 0, .height = 0},
                                          transmission::shm,
                                          false);

  EXPECT_TRUE(result.contains("i=1"));     // id = 1
  EXPECT_TRUE(result.contains("a=p"));     // Action = Placement
  EXPECT_FALSE(result.contains("t=s"));    // no transmission
  EXPECT_FALSE(result.contains("f=24"));   // no file format
  EXPECT_TRUE(result.contains("C=1"));     // keep cursor position
  EXPECT_TRUE(result.contains("z="));      // set z index
  EXPECT_FALSE(result.contains("s=600"));  // width
  EXPECT_FALSE(result.contains("v=800"));  // height
  EXPECT_TRUE(result.contains("x=0"));     // crop x offset
  EXPECT_TRUE(result.contains("y=0"));     // crop y offset
  EXPECT_TRUE(result.contains("w=0"));     // crop rect width
  EXPECT_TRUE(result.contains("h=0"));     // crop rect height
}

TEST(KittyProtocol, ImageSequence_TransmissionFormat) {
  auto result_shm = get_image_sequence("testfile",
                                       1,
                                       {.width = 100, .height = 100},
                                       {.width = 0, .height = 0},
                                       {.width = 0, .height = 0},
                                       transmission::shm,
                                       true);
  auto result_tempfile = get_image_sequence("testfile",
                                            1,
                                            {.width = 100, .height = 100},
                                            {.width = 0, .height = 0},
                                            {.width = 0, .height = 0},
                                            transmission::tempfile,
                                            true);

  EXPECT_TRUE(result_shm.contains("t=s"));
  EXPECT_TRUE(result_tempfile.contains("t=f"));
}

TEST(KittyProtocol, ImageSequence_OptionalImageDimensions) {
  auto result = get_image_sequence("testfile",
                                   1,
                                   {.width = 100, .height = 100},
                                   {.width = 0, .height = 0},
                                   {.width = 0, .height = 0},
                                   transmission::shm,
                                   true,
                                   50,
                                   50);
  EXPECT_TRUE(result.contains("c=50"));
  EXPECT_TRUE(result.contains("r=50"));
}

TEST(KittyProtocol, PathEncoding) {
  struct {
    std::string input;
    std::string expected;
  } test_paths[] = {{"shm_1234_0", "c2htXzEyMzRfMA=="},
                    {"/tmp/pdvu_28dn29", "L3RtcC9wZHZ1XzI4ZG4yOQ=="}};

  for (auto& [input, expected] : test_paths) {
    auto result = get_image_sequence(input,
                                     1,
                                     {.width = 100, .height = 100},
                                     {.width = 0, .height = 0},
                                     {.width = 0, .height = 0},
                                     transmission::shm,
                                     true);
    EXPECT_TRUE(result.contains(expected));
  }
}
