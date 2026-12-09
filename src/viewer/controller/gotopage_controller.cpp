#include "gotopage_controller.h"

#include <algorithm>
#include <charconv>
#include <optional>
#include <string_view>
#include <system_error>

#include "terminal/input_event.h"
#include "terminal/inputbar.h"
#include "terminal/terminal.h"

namespace {

std::optional<int> parse_page_index(std::string_view input, int total_pages) {
  if (input.empty() || total_pages <= 0) {
    return std::nullopt;
  }
  unsigned int page_number = 0;

  const auto [ptr, error] = std::from_chars(input.data(), input.data() + input.size(), page_number);

  if (error == std::errc::result_out_of_range) {  // clamp to last page of document
    return total_pages - 1;
  }

  if (error != std::errc{} ||
      ptr != input.data() + input.size()) {  // whole string must be a number
    return std::nullopt;
  }

  const unsigned int bounded_page =
      std::clamp(page_number, 1U, static_cast<unsigned int>(total_pages));

  return static_cast<int>(bounded_page) - 1;
}
}  // namespace

GoToPageController::GoToPageController() = default;

void GoToPageController::enter() { m_input.reset(); }

void GoToPageController::leave() { m_input.reset(); }

GoToPageController::GoToPageInputResponse GoToPageController::handle_input(const InputEvent& event,
                                                                           int total_pages) {
  switch (m_input.handle(event)) {
    case TUI::InputBar::Action::None:
      return {};
    case TUI::InputBar::Action::Changed:
      m_input.clear_error();
      return GoToPageInputResponse{.consumed = true, .redraw = true};
    case TUI::InputBar::Action::Cancelled:
      return GoToPageInputResponse{.consumed = true, .redraw = true, .close_go_to_page = true};
    case TUI::InputBar::Action::Submitted:
      if (m_input.value().empty()) {  // do nothing on empty inputs
        return GoToPageInputResponse{.consumed = true, .redraw = true, .close_go_to_page = true};
      }

      // non-empty inputs, validate first
      const auto page = parse_page_index(m_input.value(), total_pages);
      if (!page) {        // invalid input, set error and re-prompt
        m_input.reset();  // clear any existing inputs
        m_input.set_error("INVALID PAGE: ");
        return GoToPageInputResponse{.consumed = true, .redraw = true};
      }

      return GoToPageInputResponse{
          .consumed = true,
          .redraw = true,
          .close_go_to_page = true,
          .target_page = page,
      };
  }
  return {};
}

GoToPageController::GoToPagePresentation GoToPageController::presentation(const TermSize& ts) {
  return GoToPagePresentation{
      .bottom_bar_sequence = m_input.render_sequence(ts),
      .show_cursor = true,
  };
}