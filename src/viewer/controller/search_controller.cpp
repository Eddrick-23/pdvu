#include "search_controller.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <ranges>
#include <vector>

#include "plog/Log.h"
#include "render/parser.h"
#include "search/search_engine_interface.h"
#include "search/search_types.h"
#include "terminal/tui.h"
#include "utils/geometry.h"

SearchController::SearchController(std::unique_ptr<ISearchEngine> engine)
    : m_engine(std::move(engine)) {}

void SearchController::enter() {
  m_phase = SearchPhase::Editing;
  m_engine->cancel_search();
  m_active_id.reset();
  m_completed.reset();
  m_input.reset();
  m_submitted_query.clear();
}

void SearchController::leave() {
  m_engine->cancel_search();
  m_active_id.reset();
  m_completed.reset();
  m_input.reset();
  m_submitted_query.clear();
}

SearchController::SearchInputResponse SearchController::handle_input(const InputEvent& event) {
  switch (m_phase) {
    case SearchPhase::Editing:
      return handle_input_editing(event);
    case SearchPhase::Searching:
      return handle_input_searching(event);
    case SearchPhase::Results:
      return handle_input_results(event);
  }
  return {};
}

std::vector<geometry::PageQuad> SearchController::highlights_for_page(pdf::Parser& page_parser,
                                                                      int page_num) const {
  if (!m_completed) {
    return {};
  }

  const auto& matching_pages = m_completed->matching_pages;
  if (std::ranges::find(matching_pages, page_num) == matching_pages.end()) {
    return {};
  }

  const auto hits = page_parser.search_page(page_num, m_completed->query);
  if (!hits) {
    return {};
  }

  std::vector<geometry::PageQuad> quads;
  for (const auto& hit : *hits) {
    quads.insert(quads.end(), hit.quads.begin(), hit.quads.end());
  }

  return quads;
}

SearchController::SearchInputResponse SearchController::handle_input_editing(
    const InputEvent& event) {
  if (event.key == key_escape) {
    if (m_completed.has_value()) {
      m_phase = SearchPhase::Results;
      return SearchInputResponse{.redraw = true};
    }
    return SearchInputResponse{.close_search = true};
  }

  switch (m_input.handle(event)) {
    case TUI::InputBar::Action::None:
      return {};
    case TUI::InputBar::Action::Changed:
      m_input.clear_error();
      return SearchInputResponse{.consumed = true, .redraw = true};
    case TUI::InputBar::Action::Cancelled:
      return SearchInputResponse{.consumed = true, .redraw = true, .close_search = true};
    case TUI::InputBar::Action::Submitted:
      if (m_input.value().empty()) {  // exit on empty inputs
        return SearchInputResponse{.consumed = true, .redraw = true, .close_search = true};
      }

      try {
        m_input.clear_error();
        m_submitted_query = std::string(m_input.value());
        m_active_id = m_engine->request_search(m_submitted_query);
      } catch (const std::exception& e) {
        m_engine->cancel_search();
        m_active_id.reset();
        m_submitted_query.clear();

        m_input.set_error("SEARCH FAILED: ");
        PLOG_ERROR << "Could not submit search: " << e.what();
        return SearchInputResponse{.consumed = true, .redraw = true};
      }

      PLOG_INFO << "Submitted search: " << m_submitted_query;
      m_phase = SearchPhase::Searching;
      return SearchInputResponse{.consumed = true, .redraw = true};
  }
  return {};
}

SearchController::SearchInputResponse SearchController::handle_input_searching(
    const InputEvent& event) {
  if (event.key == key_escape) {
    if (m_completed.has_value()) {
      m_engine->cancel_search();
      m_active_id.reset();
      m_phase = SearchPhase::Results;
      return SearchInputResponse{.redraw = true};
    }
    return SearchInputResponse{.close_search = true};
  }
  return {};
}

SearchController::SearchInputResponse SearchController::handle_input_results(
    const InputEvent& event) {
  if (event.key == key_escape) {
    return SearchInputResponse{.close_search = true};
  }

  switch (event.key) {
    case key_char:
      if (event.char_value == '/') {
        m_phase = SearchPhase::Editing;
        return SearchInputResponse{.redraw = true};
      }
      if (event.char_value == 'n') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::NextMatchingPage,
        };
      }
      if (event.char_value == 'N') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::PreviousMatchingPage,
        };
      }
      if (event.char_value == '=' || event.char_value == '+') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::ZoomIn,
        };
      }
      if (event.char_value == '-' || event.char_value == '_') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::ZoomOut,
        };
      }
      if (event.char_value == 'z') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::ResetZoom,
        };
      }
      if (event.char_value == 'w') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::PanUp,
        };
      }
      if (event.char_value == 'W') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::PanUpLarge,
        };
      }
      if (event.char_value == 's') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::PanDown,
        };
      }
      if (event.char_value == 'S') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::PanDownLarge,
        };
      }
      if (event.char_value == 'a') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::PanLeft,
        };
      }
      if (event.char_value == 'A') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::PanLeftLarge,
        };
      }
      if (event.char_value == 'd') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::PanRight,
        };
      }
      if (event.char_value == 'D') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::PanRightLarge,
        };
      }
      if (event.char_value == 'r') {
        return SearchInputResponse{
            .consumed = true,
            .action = PageAction::RotateClockwise,
        };
      }
      break;
    case key_left_arrow:
      return SearchInputResponse{
          .consumed = true,
          .action = PageAction::PreviousPage,
      };
    case key_right_arrow:
      return SearchInputResponse{
          .consumed = true,
          .action = PageAction::NextPage,
      };
    default:
      break;
  }
  return {};
}

int SearchController::find_next_matching_page(int page_num) {
  if (m_completed.has_value()) {
    auto it = std::ranges::upper_bound(m_completed->matching_pages, page_num);
    if (it != m_completed->matching_pages.end()) {
      return *it;
    }
  }
  return page_num;
}

int SearchController::find_previous_matching_page(int page_num) {
  if (m_completed.has_value()) {
    auto it = std::ranges::lower_bound(m_completed->matching_pages, page_num);
    if (it != m_completed->matching_pages.begin()) {  // find current page_num and step back by one
      return *std::prev(it);
    }
  }
  return page_num;
}

bool SearchController::update() {
  auto result = m_engine->get_result();
  if (!result) {
    return false;
  }

  if (!m_active_id || result->id != *m_active_id) {
    return false;
  }

  m_active_id.reset();

  switch (result->outcome) {
    case search::SearchOutcome::Completed:
      m_completed = CompletedSearch{
          .query = m_submitted_query,
          .matching_pages = std::move(result->matching_pages),
          .elapsed = result->elapsed,
      };
      m_phase = SearchPhase::Results;
      PLOG_INFO << "Found " << m_completed->matching_pages.size() << " matching pages";
      break;

    case search::SearchOutcome::Cancelled:
      PLOG_INFO << "Search cancelled";
      m_phase = SearchPhase::Editing;
      break;

    case search::SearchOutcome::Failed:
      PLOG_ERROR << "Search failed: " << result->error_info;
      m_input.set_error("SEARCH FAILED: ");
      m_phase = SearchPhase::Editing;
      break;
  }

  return true;
}

SearchController::SearchPresentation SearchController::presentation(const TermSize& ts) {
  switch (m_phase) {
    case SearchPhase::Editing:
      return SearchPresentation{
          .bottom_bar_sequence = m_input.render_sequence(ts),
          .show_cursor = true,
      };
    case SearchPhase::Searching:
      return SearchPresentation{
          .bottom_bar_sequence = TUI::searching_status_bar(ts, m_submitted_query),
          .show_cursor = false,
      };
    case SearchPhase::Results:
      return SearchPresentation{
          .bottom_bar_sequence = TUI::search_result_status_bar(
              ts, m_completed->query, m_completed->matching_pages.size(), m_completed->elapsed),
          .show_cursor = false,
      };
  }

  return {};
}
