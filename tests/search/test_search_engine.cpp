#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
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
using ::testing::Throw;

constexpr std::string_view g_fixtures_dir = PDVU_TEST_FIXTURES_DIR;

std::filesystem::path fixtures_dir() {
  static std::filesystem::path path{g_fixtures_dir};
  return path;
}

auto pdf_file_path(std::string_view filename) { return fixtures_dir() / "pdf" / filename; }

std::optional<SearchEngine::SearchCompletion> wait_for_result(SearchEngine& engine) {
  using namespace std::chrono_literals;
  const auto deadline = std::chrono::steady_clock::now() + 2s;

  do {
    if (auto result = engine.get_result()) {
      return result;
    }
    std::this_thread::sleep_for(1ms);
  } while (std::chrono::steady_clock::now() < deadline);

  return std::nullopt;
}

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
  const auto id = engine.request_search("needle");
  const auto result = wait_for_result(engine);

  ASSERT_TRUE(result.has_value()) << "Search did not complete";
  EXPECT_EQ(result->id, id);
  ASSERT_EQ(result->outcome, SearchEngine::SearchOutcome::Completed) << result->error_info;
  EXPECT_THAT(result->matching_pages, testing::ElementsAre(1, 2));
};
TEST(SearchEngineTest, ReturnsCancelledCompletion) {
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
  const auto id = engine.request_search("needle");
  engine.cancel_search();

  const auto result = wait_for_result(engine);

  ASSERT_TRUE(result.has_value()) << "Search did not complete";
  EXPECT_EQ(result->id, id);
  EXPECT_EQ(result->outcome, SearchEngine::SearchOutcome::Cancelled);
  EXPECT_TRUE(result->matching_pages.empty());
};

TEST(SearchEngineTest, ParserExceptionReturnsFailedCompletion) {
  NiceMock<MockParser> prototype;

  ON_CALL(prototype, duplicate()).WillByDefault([]() {
    auto parser = std::make_unique<NiceMock<MockParser>>();
    ON_CALL(*parser, num_pages()).WillByDefault(Return(3));
    ON_CALL(*parser, search_page(_, _)).WillByDefault(Throw(std::runtime_error("error in search")));
    return parser;
  });

  SearchEngine engine(prototype);
  const auto id = engine.request_search("needle");
  const auto result = wait_for_result(engine);

  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->id, id);
  EXPECT_EQ(result->outcome, SearchEngine::SearchOutcome::Failed);
  EXPECT_TRUE(result->matching_pages.empty());
};

TEST(SearchEngineIntegration, FindsMatchingPage) {
  auto parser = pdf::MuPDFParser(false);
  ASSERT_TRUE(parser.load_document(pdf_file_path("multi_page.pdf")));

  SearchEngine engine(parser);
  const auto id = engine.request_search("Page 2");
  const auto result = wait_for_result(engine);

  ASSERT_TRUE(result.has_value()) << "Search did not complete";
  EXPECT_EQ(result->id, id);
  ASSERT_EQ(result->outcome, SearchEngine::SearchOutcome::Completed) << result->error_info;
  EXPECT_THAT(result->matching_pages, testing::ElementsAre(1));
}

TEST(SearchEngineIntegration, ReturnsCancelledCompletion) {
  auto parser = pdf::MuPDFParser(false);
  ASSERT_TRUE(parser.load_document(pdf_file_path("multi_page.pdf")));

  SearchEngine engine(parser);
  const auto id = engine.request_search("Page 2");
  engine.cancel_search();
  const auto result = wait_for_result(engine);

  ASSERT_TRUE(result.has_value()) << "Search did not complete";
  EXPECT_EQ(result->id, id);
  EXPECT_EQ(result->outcome, SearchEngine::SearchOutcome::Cancelled);
  EXPECT_TRUE(result->matching_pages.empty());
}

}  // namespace
