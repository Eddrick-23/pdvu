#include <gtest/gtest.h>
#include <terminal/input_event.h>
#include <terminal/terminal.h>
#include <viewer/controller/gotopage_controller.h>

TEST(GoToPageController, valid_input_returns_zero_indexed_page) {
  GoToPageController controller{};
  controller.handle_input({.key = key_char, .char_value = '3'}, 10);
  const auto response = controller.handle_input({.key = key_enter}, 10);

  ASSERT_TRUE(response.target_page.has_value());
  ASSERT_EQ(*response.target_page, 2);
  EXPECT_TRUE(response.consumed);
  EXPECT_TRUE(response.redraw);
  EXPECT_TRUE(response.close_go_to_page);
};

TEST(GoToPageController, invalid_input_stays_open_and_shows_error) {
  GoToPageController controller{};
  controller.handle_input({.key = key_char, .char_value = '3'}, 10);
  controller.handle_input({.key = key_char, .char_value = 'x'}, 10);
  const auto response = controller.handle_input({.key = key_enter}, 10);

  EXPECT_FALSE(response.target_page.has_value());
  EXPECT_FALSE(response.close_go_to_page);
  EXPECT_TRUE(response.consumed);
  EXPECT_TRUE(response.redraw);

  TermSize size{};
  size.columns = 80;
  size.rows = 40;
  const auto presentation = controller.presentation(size);
  EXPECT_TRUE(presentation.bottom_bar_sequence.contains("INVALID PAGE:"));
};

TEST(GoToPageController, zero_clamps_to_first_page) {
  GoToPageController controller{};
  controller.handle_input({.key = key_char, .char_value = '0'}, 10);
  const auto response = controller.handle_input({.key = key_enter}, 10);

  ASSERT_TRUE(response.target_page.has_value());
  ASSERT_EQ(*response.target_page, 0);
};

TEST(GoToPageController, large_number_clamps_to_last_page) {
  GoToPageController controller{};
  controller.handle_input({.key = key_char, .char_value = '9'}, 5);
  const auto response = controller.handle_input({.key = key_enter}, 5);

  ASSERT_TRUE(response.target_page.has_value());
  ASSERT_EQ(*response.target_page, 4);
};

TEST(GoToPageController, esc_closes_without_target_page) {
  GoToPageController controller{};
  controller.handle_input({.key = key_char, .char_value = '3'}, 10);
  const auto response = controller.handle_input({.key = key_escape}, 10);
  ASSERT_TRUE(response.close_go_to_page);
  ASSERT_FALSE(response.target_page.has_value());
};

TEST(GoToPageController, empty_entry_closes_without_target_page) {
  GoToPageController controller{};
  const auto response = controller.handle_input({.key = key_enter}, 10);

  ASSERT_TRUE(response.close_go_to_page);
  ASSERT_FALSE(response.target_page.has_value());
};

TEST(GoToPageController, idle_input_no_state_change) {
  GoToPageController controller{};
  const auto response = controller.handle_input({.key = key_none}, 10);
  ASSERT_FALSE(response.consumed);
  ASSERT_FALSE(response.redraw);
  ASSERT_FALSE(response.close_go_to_page);
  ASSERT_FALSE(response.target_page.has_value());
};

TEST(GoToPageController, leaving_and_reenter_starts_with_empty_input) {
  GoToPageController controller{};
  controller.handle_input({.key = key_char, .char_value = '3'}, 10);
  controller.handle_input({.key = key_escape}, 10);
  // simulate viewer calling leave and enter
  controller.leave();
  controller.enter();
  controller.handle_input({.key = key_char, .char_value = '5'}, 10);
  const auto response = controller.handle_input({.key = key_enter}, 10);

  ASSERT_TRUE(response.target_page.has_value());
  ASSERT_EQ(*response.target_page, 4);
};
