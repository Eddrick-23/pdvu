#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>

#include "render/parser.h"
#include "search/search_engine.h"

namespace {
class MockParser : public pdf::Parser {
 public:
  MOCK_METHOD(void, clear_doc, (), (override));
  MOCK_METHOD(bool, load_document, (const std::filesystem::path&), (override));
  MOCK_METHOD(const std::string&, get_document_name, (), (const, override));
  MOCK_METHOD(std::optional<pdf::PageSpecs>, page_specs, (int), (const, override));
  MOCK_METHOD(int, num_pages, (), (const, override));
  MOCK_METHOD(std::optional<pdf::DisplayListHandle>, get_display_list, (int), (override));
  MOCK_METHOD(void, write_section,
              (int, int, float, const pdf::PageSpecs&, pdf::DisplayListHandle, unsigned char*,
               pdf::Rect),
              (override));
  MOCK_METHOD(std::optional<pdf::PageSearchResults>, search_page, (int, std::string_view),
              (override));
  MOCK_METHOD(std::unique_ptr<pdf::Parser>, duplicate, (), (const, override));
};

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

constexpr std::string_view g_fixtures_dir = PDVU_TEST_FIXTURES_DIR;

std::filesystem::path fixtures_dir() {
  static std::filesystem::path path{g_fixtures_dir};
  return path;
}

auto pdf_file_path(std::string_view filename) { return fixtures_dir() / "pdf" / filename; }

TEST(SearchEngineTest, ReturnsOnlyPagesWithMatches) {
  NiceMock<MockParser> prototype;

  ON_CALL(prototype, duplicate()).WillByDefault([]() {
    auto parser = std::make_unique<NiceMock<MockParser>>();

    ON_CALL(*parser, num_pages()).WillByDefault(Return(3));
    // Pages have no matches unless configured otherwise
    ON_CALL(*parser, search_page(_, _)).WillByDefault(Return(pdf::PageSearchResults{}));
    ON_CALL(*parser, search_page(1, _)).WillByDefault(Return(pdf::PageSearchResults{2}));
    ON_CALL(*parser, search_page(2, _)).WillByDefault(Return(pdf::PageSearchResults{1}));

    return parser;
  });

  SearchEngine engine(prototype);
  const auto result = engine.request_search("needle", {});

  ASSERT_TRUE(result.has_value());
  EXPECT_THAT(*result, testing::ElementsAre(1, 2));
};
TEST(SearchEngineTest, ReturnsNulloptWhenCancelled) {
  NiceMock<MockParser> prototype;

  ON_CALL(prototype, duplicate()).WillByDefault([]() {
    auto parser = std::make_unique<NiceMock<MockParser>>();

    ON_CALL(*parser, num_pages()).WillByDefault(Return(3));
    // Pages have no matches unless configured otherwise
    ON_CALL(*parser, search_page(_, _)).WillByDefault(Return(pdf::PageSearchResults{}));
    ON_CALL(*parser, search_page(1, _)).WillByDefault(Return(pdf::PageSearchResults{2}));
    ON_CALL(*parser, search_page(2, _)).WillByDefault(Return(pdf::PageSearchResults{1}));

    return parser;
  });

  SearchEngine engine(prototype);
  std::stop_source stop;
  stop.request_stop();

  const auto result = engine.request_search("needle", stop.get_token());

  EXPECT_FALSE(result.has_value());
};

TEST(SearchEngineIntegration, FindsMatchingPage) {
  auto parser = pdf::MuPDFParser(false);
  ASSERT_TRUE(parser.load_document(pdf_file_path("multi_page.pdf")));

  SearchEngine engine(parser);
  auto result = engine.request_search("Page 2", {});
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(*result, std::vector<int>{1});
}

TEST(SearchEngineIntegration, ReturnsNulloptWhenCancelled) {
  auto parser = pdf::MuPDFParser(false);
  ASSERT_TRUE(parser.load_document(pdf_file_path("multi_page.pdf")));

  SearchEngine engine(parser);
  std::stop_source stop;
  stop.request_stop();
  auto result = engine.request_search("Page 2", stop.get_token());
  ASSERT_FALSE(result.has_value());
}
}  // namespace
