#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "search/search_engine_interface.h"
#include "search/search_types.h"
#include "viewer/controller/search_controller.h"

namespace {
using search::RequestId;
using search::SearchCompletion;

class MockEngine : public ISearchEngine {
 public:
  MOCK_METHOD(RequestId, request_search, (std::string), (override));
  MOCK_METHOD(void, cancel_search, (), (override));
  MOCK_METHOD(std::optional<SearchCompletion>, get_result, (), (override));
};

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::Throw;

TEST(SearchController, SubmitsQueryOnEnter) {
  auto engine = std::make_unique<NiceMock<MockEngine>>();
  const std::string query = "needle";
  EXPECT_CALL(*engine, request_search(query)).Times(1).WillOnce(Return(RequestId{7}));

  SearchController controller(std::move(engine));
  controller.enter();
  for (const char ch : query) {
    controller.handle_input({.key = key_char, .char_value = ch});
  }

  const auto response = controller.handle_input({.key = key_enter});

  EXPECT_TRUE(response.redraw);
  EXPECT_TRUE(response.consumed);
  EXPECT_FALSE(response.close_search);
}

TEST(SearchController, LeavesSearchOnEmptyInput) {
  auto engine = std::make_unique<NiceMock<MockEngine>>();
  EXPECT_CALL(*engine, request_search).Times(0);

  SearchController controller(std::move(engine));
  controller.enter();

  const auto response = controller.handle_input({.key = key_enter});

  EXPECT_TRUE(response.redraw);
  EXPECT_TRUE(response.consumed);
  EXPECT_TRUE(response.close_search);
}

TEST(SearchController, UpdateReturnsFalseWhenNoCompletion) {
  auto engine = std::make_unique<NiceMock<MockEngine>>();
  const std::string query = "needle";
  EXPECT_CALL(*engine, request_search(query)).Times(1).WillOnce(Return(RequestId{7}));
  EXPECT_CALL(*engine, get_result).WillOnce(Return(std::nullopt));

  SearchController controller(std::move(engine));
  controller.enter();

  for (const char ch : query) {
    controller.handle_input({.key = key_char, .char_value = ch});
  }
  controller.handle_input({.key = key_enter});

  EXPECT_FALSE(controller.update());
}

TEST(SearchController, AcceptsMatchingCompletion) {
  auto engine = std::make_unique<NiceMock<MockEngine>>();
  const std::string query = "needle";
  constexpr RequestId request_id = 7;
  EXPECT_CALL(*engine, request_search(query)).Times(1).WillOnce(Return(request_id));
  EXPECT_CALL(*engine, get_result())
      .WillOnce(Return(SearchCompletion{
          .id = request_id,
          .outcome = search::SearchOutcome::Completed,
          .matching_pages = {1, 4, 7},
          .error_info = {},
      }));

  SearchController controller(std::move(engine));
  controller.enter();
  for (const char ch : query) {
    controller.handle_input({.key = key_char, .char_value = ch});
  }
  controller.handle_input({.key = key_enter});

  ASSERT_TRUE(controller.update());
}

TEST(SearchController, IgnoresStaleCompletionAndAcceptsActiveCompletion) {
  auto engine = std::make_unique<NiceMock<MockEngine>>();
  const std::string query = "needle";
  constexpr RequestId request_id = 7;
  EXPECT_CALL(*engine, request_search(query)).Times(1).WillOnce(Return(request_id));
  EXPECT_CALL(*engine, get_result())
      .WillOnce(Return(SearchCompletion{
          // stale completion result, should be rejected
          .id = request_id - 1,
          .outcome = search::SearchOutcome::Completed,
          .matching_pages = {2, 8},
          .error_info = {},
      }))
      .WillOnce(Return(SearchCompletion{
          .id = request_id,
          .outcome = search::SearchOutcome::Completed,
          .matching_pages = {1, 4, 7},
          .error_info = {},
      }));

  SearchController controller(std::move(engine));
  controller.enter();
  for (const char ch : query) {
    controller.handle_input({.key = key_char, .char_value = ch});
  }
  controller.handle_input({.key = key_enter});

  EXPECT_FALSE(controller.update());  // first return value is stale result
  ASSERT_TRUE(controller.update());   // id matches the request_id, accepted
}

TEST(SearchController, LeaveRequestsCancellation) {
  auto engine = std::make_unique<NiceMock<MockEngine>>();
  auto* mock_engine = engine.get();
  const std::string query = "needle";
  constexpr RequestId request_id = 7;
  EXPECT_CALL(*engine, request_search(query)).Times(1).WillOnce(Return(request_id));
  EXPECT_CALL(*engine, get_result())
      .WillOnce(Return(SearchCompletion{
          .id = request_id,
          .outcome = search::SearchOutcome::Completed,
          .matching_pages = {1, 4, 7},
          .error_info = {},
      }));

  SearchController controller(std::move(engine));
  controller.enter();
  for (const char ch : query) {
    controller.handle_input({.key = key_char, .char_value = ch});
  }
  controller.handle_input({.key = key_enter});
  ASSERT_TRUE(controller.update());

  const auto close_response = controller.handle_input({.key = key_escape});
  ASSERT_TRUE(close_response.close_search);

  EXPECT_CALL(*mock_engine, cancel_search()).Times(1);

  controller.leave();
}

TEST(SearchController, EscapeWhileSearchingRequestsLeave) {
  auto engine = std::make_unique<NiceMock<MockEngine>>();
  auto* mock_engine = engine.get();
  const std::string query = "needle";
  constexpr RequestId request_id = 7;
  EXPECT_CALL(*engine, request_search(query)).Times(1).WillOnce(Return(request_id));
  EXPECT_CALL(*engine, get_result()).WillOnce(Return(std::nullopt));

  SearchController controller(std::move(engine));
  controller.enter();
  for (const char ch : query) {
    controller.handle_input({.key = key_char, .char_value = ch});
  }
  controller.handle_input({.key = key_enter});
  ASSERT_FALSE(controller.update());

  const auto close_response = controller.handle_input({.key = key_escape});
  ASSERT_TRUE(close_response.close_search);

  EXPECT_CALL(*mock_engine, cancel_search()).Times(1);

  controller.leave();
}

struct PhaseInputCase {
  const char* name;
  InputEvent input;
  bool is_page_shortcut;
};

class SearchControllerInputByPhase : public ::testing::TestWithParam<PhaseInputCase> {};

TEST_P(SearchControllerInputByPhase, ProducesPageActionsOnlyForShortcutsInResults) {
  const auto& test_case = GetParam();
  auto engine = std::make_unique<NiceMock<MockEngine>>();
  constexpr RequestId request_id = 7;
  EXPECT_CALL(*engine, request_search(_)).Times(1).WillOnce(Return(request_id));
  EXPECT_CALL(*engine, get_result())
      .WillOnce(Return(SearchCompletion{
          .id = request_id,
          .outcome = search::SearchOutcome::Completed,
          .matching_pages = {1},
          .error_info = {},
      }));

  SearchController controller(std::move(engine));
  controller.enter();
  for (const char ch : std::string{"needle"}) {
    controller.handle_input({.key = key_char, .char_value = ch});
  }

  const auto editing_response = controller.handle_input(test_case.input);
  EXPECT_EQ(editing_response.action, SearchController::PageAction::None);

  controller.handle_input({.key = key_enter});
  ASSERT_TRUE(controller.update());

  const auto results_response = controller.handle_input(test_case.input);
  if (test_case.is_page_shortcut) {
    EXPECT_NE(results_response.action, SearchController::PageAction::None);
  } else {
    EXPECT_EQ(results_response.action, SearchController::PageAction::None);
  }
}

INSTANTIATE_TEST_SUITE_P(
    ShortcutAndOrdinaryKeys, SearchControllerInputByPhase,
    ::testing::Values(PhaseInputCase{"NextMatch", {.key = key_char, .char_value = 'n'}, true},
                      PhaseInputCase{"Rotate", {.key = key_char, .char_value = 'r'}, true},
                      PhaseInputCase{"Pan", {.key = key_char, .char_value = 'w'}, true},
                      PhaseInputCase{"LargePan", {.key = key_char, .char_value = 'W'}, true},
                      PhaseInputCase{"Zoom", {.key = key_char, .char_value = '+'}, true},
                      PhaseInputCase{"PreviousPage", {.key = key_left_arrow}, true},
                      PhaseInputCase{"NextPage", {.key = key_right_arrow}, true},
                      PhaseInputCase{"OrdinaryLetter", {.key = key_char, .char_value = 'x'}, false},
                      PhaseInputCase{"Digit", {.key = key_char, .char_value = '9'}, false},
                      PhaseInputCase{"Punctuation", {.key = key_char, .char_value = '?'}, false}),
    [](const ::testing::TestParamInfo<PhaseInputCase>& info) { return info.param.name; });

}  // namespace
