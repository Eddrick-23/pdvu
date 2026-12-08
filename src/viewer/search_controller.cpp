#include "search_controller.h"

#include "plog/Log.h"
#include "search/search_engine.h"
#include "terminal/tui.h"

SearchController::SearchController(SearchEngine& engine) : m_engine(engine) {}

void SearchController::enter() {
  m_engine.cancel_search();
  m_active_id.reset();
  m_input.reset();
  m_submitted_query.clear();
}

void SearchController::leave() {
  m_engine.cancel_search();
  m_active_id.reset();
  m_input.reset();
  m_submitted_query.clear();
}

SearchController::SearchInputResponse SearchController::handle_input(const InputEvent& event) {
  if (event.key == key_escape) {
    return SearchInputResponse{.close_search = true};
  }
  if (m_active_id) {  // block editing while a search is active
    return SearchInputResponse{};
  }

  switch (m_input.handle(event)) {
    case TUI::InputBar::Action::None:
      return {};
    case TUI::InputBar::Action::Changed:
      m_input.clear_error();
      return SearchInputResponse{.redraw = true};
    case TUI::InputBar::Action::Cancelled:
      // TODO have to set based on whether we have an active search result
      // If already have result then shouldn't close search
      return SearchInputResponse{.redraw = true, .close_search = true};
    case TUI::InputBar::Action::Submitted:
      if (m_input.value().empty()) {  // do nothing on empty inputs
        return SearchInputResponse{.redraw = true, .close_search = true};
      }
      // TODO perhaps a bottom bar ui to track search result and show how to navigate highlights?

      try {
        m_input.clear_error();
        m_submitted_query = std::string(m_input.value());
        m_active_id = m_engine.request_search(m_submitted_query);
      } catch (const std::exception& e) {
        m_engine.cancel_search();
        m_active_id.reset();
        m_submitted_query.clear();

        m_input.set_error("SEARCH FAILED: ");
        PLOG_ERROR << "Could not submit search: " << e.what();
        return SearchInputResponse{.redraw = true};
      }

      PLOG_INFO << "Submitted search: " << m_submitted_query;
      return SearchInputResponse{.consumed = true, .redraw = true};
  }

  return {};
}

bool SearchController::update() {
  const auto result = m_engine.get_result();
  if (!result) {
    return false;
  }

  if (!m_active_id || result->id != *m_active_id) {
    return false;
  }

  m_active_id.reset();

  switch (result->outcome) {
    case SearchEngine::SearchOutcome::Completed:
      PLOG_INFO << "Found " << result->matching_pages.size() << " matching pages";
      break;

    case SearchEngine::SearchOutcome::Cancelled:
      PLOG_INFO << "Search cancelled";
      break;

    case SearchEngine::SearchOutcome::Failed:
      PLOG_ERROR << "Search failed: " << result->error_info;
      m_input.set_error("SEARCH FAILED: ");
      break;
  }

  return true;
}

SearchController::SearchPresentation SearchController::presentation(const TermSize& ts) {
  // TODO if search complete then render completed status bar;
  if (!m_active_id) {
    return SearchPresentation{
        .bottom_bar_sequence = m_input.render_sequence(ts),
        .show_cursor = true,
    };
  }

  return SearchPresentation{
      .bottom_bar_sequence = TUI::search_status_bar(ts, m_submitted_query),
      .show_cursor = false,
  };
}