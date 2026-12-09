#pragma once

#include <optional>
#include <string>

#include "terminal/input_event.h"
#include "terminal/inputbar.h"
#include "terminal/terminal.h"

class GoToPageController {
 public:
  explicit GoToPageController();

  /**
   * @brief Starts a fresh input session.
   */
  void enter();

  /**
   * @brief Clears session state.
   */
  void leave();

  // TODO may want to centralise to ControllerResponse and ControllerPresentation since similar api
  struct GoToPageInputResponse {
    bool consumed = false;          ///< Prevent further handling of this input event.
    bool redraw = false;            ///< Presentation changed and should be redrawn.
    bool close_go_to_page = false;  ///< Caller should leave go_to_page mode and call leave().
    std::optional<int> target_page = std::nullopt;  ///< zero-based; set on valid submission.
  };

  struct GoToPagePresentation {
    std::string bottom_bar_sequence;  ///< Terminal sequence for the bottom row.
    bool show_cursor = false;         ///< Whether the input cursor should be visible.
  };

  /**
   * @brief Processes editing and submission; requests closure on Escape or empty/valid submission.
   * Does not change the viewer's mode or write terminal output.
   */
  GoToPageInputResponse handle_input(const InputEvent& event, int total_pages);

  /**
   * @brief Returns sequence to render ui based on internal input state.
   * @return GoToPagePresentation containing bottom bar sequence and whether to show cursor.
   */
  GoToPagePresentation presentation(const TermSize& ts);

 private:
  TUI::InputBar m_input{"GO TO PAGE: "};
};