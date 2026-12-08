#pragma once
#include "keys.h"
#include "search/search_engine.h"
#include "terminal/inputbar.h"
#include "terminal/terminal.h"

/**
 * @brief Handles SearchUI state management logic
 */
class SearchController {
 public:
  explicit SearchController(SearchEngine& engine);

  /**
   * @brief Enters into fresh search state
   */
  void enter();

  /**
   * @brief Cancels any existing searches and reset internal state to default
   */
  void leave();

  struct SearchInputResponse {
    bool consumed = false;  ///< Input consumed, search ongoing
    bool redraw = false;    ///<
    bool close_search = false;
  };

  struct SearchPresentation {
    std::string bottom_bar_sequence;
    bool show_cursor = false;
  };

  /**
   * @brief Handles an input event and return shared ui state for viewer to react to.
   * @param event
   * @return SearchInputResponse indicating search ui state
   */
  SearchInputResponse handle_input(const InputEvent& event);

  /**
   * @breif Queries SearchEngine for search results, updating internal state
   * @return true if new search result obtained else false
   */
  bool update();

  /**
   * @brief Returns sequence to render ui based on internal search state
   * @param ts
   * @return SearchPresentation containing bottom bar sequence and whether to show cursor.
   */
  SearchPresentation presentation(const TermSize& ts);

 private:
  // TODO check if take reference or just hold unique_ptr to engine?
  SearchEngine& m_engine;
  TUI::InputBar m_input{"SEARCH: "};
  std::optional<SearchEngine::RequestId> m_active_id;
  // std::optional<SearchEngine::SearchCompletion> m_search_result; // TODO check if need?
  std::string m_submitted_query;
};
