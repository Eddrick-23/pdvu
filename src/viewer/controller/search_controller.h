#pragma once
#include <chrono>
#include <memory>
#include <vector>

#include "render/parser.h"
#include "search/search_engine_interface.h"
#include "search/search_types.h"
#include "terminal/input_event.h"
#include "terminal/inputbar.h"
#include "terminal/terminal.h"
#include "utils/geometry.h"

/**
 * @brief Manages search input, submission, completion, and presentation.
 * @note Call on the viewer thread. Owns a SearchEngine instance.
 * The caller applies mode transitions and writes presentation output.
 */
class SearchController {
 public:
  explicit SearchController(std::unique_ptr<ISearchEngine> engine);

  /**
   * @brief Requests cancellation of active searches and starts a fresh input session.
   */
  void enter();

  /**
   * @brief Requests cancellation and clears session state without waiting for completion.
   */
  void leave();

  enum class PageAction {
    None,
    PreviousPage,
    NextPage,
    PreviousMatchingPage,
    NextMatchingPage,
    ZoomIn,
    ZoomOut,
    ResetZoom,
    PanUp,
    PanDown,
    PanLeft,
    PanRight,
    PanUpLarge,
    PanDownLarge,
    PanLeftLarge,
    PanRightLarge,
    RotateClockwise,
  };

  struct SearchInputResponse {
    bool consumed = false;                 ///< Prevent further handling of this input event.
    bool redraw = false;                   ///< Presentation changed and should be redrawn.
    bool close_search = false;             ///< Caller should leave search mode and call leave().
    PageAction action = PageAction::None;  ///< Caller to handle page actions if any.
  };

  struct SearchPresentation {
    std::string bottom_bar_sequence;  ///< Terminal sequence for the bottom row.
    bool show_cursor = false;         ///< Whether the input cursor should be visible.
  };

  /**
   * @brief Processes editing and submission; requests closure on Escape.
   * Editing is disabled while a request is active.
   * Does not change the viewer's mode or write terminal output.
   */
  SearchInputResponse handle_input(const InputEvent& event);

  /**
   * @brief Borrows a parser to perform a synchronous parse for highlight boxes.
   * @note Query string and page hits used is based on the latest stored SearchOutcome.
   */
  std::vector<geometry::PageQuad> highlights_for_page(pdf::Parser& page_parser, int page_num) const;

  /**
   * @brief Based on existing search hits, searches the closest page hit after input page.
   * @param page_num Current page
   * @return Next page with a search hit, or input if next page could not be found.
   */
  int find_next_matching_page(int page_num);

  /**
   * @brief Based on existing search hits, searches the closest page hit before input page.
   * @param page_num Current page
   * @return Next page with a search hit, or input if next page could not be found.
   */
  int find_previous_matching_page(int page_num);

  /**
   * @brief Polls without waiting and applies a completion for the active request.
   * @return True when a matching completion updates state; false otherwise.
   * Stale completions are consumed and ignored.
   */
  bool update();

  /**
   * @brief Returns sequence to render ui based on internal search state.
   * @return SearchPresentation containing bottom bar sequence and whether to show cursor.
   */
  SearchPresentation presentation(const TermSize& ts);

 private:
  /// Helper for input handling in Editing phase
  SearchInputResponse handle_input_editing(const InputEvent& event);
  /// Helper for input handling in Searching phase
  SearchInputResponse handle_input_searching(const InputEvent& event);
  /// Helper for input handling in Results phase
  SearchInputResponse handle_input_results(const InputEvent& event);

  struct CompletedSearch {
    std::string query;
    std::vector<int> matching_pages;
    std::chrono::nanoseconds elapsed;
  };

  std::unique_ptr<ISearchEngine> m_engine;  ///< Owned engine; search requests are managed here
  TUI::InputBar m_input{"SEARCH: "};
  std::optional<search::RequestId> m_active_id;
  std::optional<CompletedSearch> m_completed;
  std::string m_submitted_query;

  enum class SearchPhase {
    Editing,
    Searching,
    Results,
  };
  SearchPhase m_phase = SearchPhase::Editing;
};
