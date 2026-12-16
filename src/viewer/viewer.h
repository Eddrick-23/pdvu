#pragma once
#include <cstddef>
#include <memory>
#include <optional>
#include <string>

#include "controller/gotopage_controller.h"
#include "controller/search_controller.h"
#include "frame_layout.h"
#include "pageview.h"
#include "render/highlight_layer.h"
#include "render/parser.h"
#include "render/render_engine.h"
#include "terminal/terminal.h"
#include "ui_mode.h"
#include "utils/resize_debouncer.h"
#include "utils/transmission.h"

class Viewer {
 public:
  /**
   * @brief Initializes the Viewer and resolves the requested transmission medium,
   * falling back to tempfile storage when shared memory is unavailable.
   */
  Viewer(std::unique_ptr<pdf::Parser> main_parser, std::unique_ptr<RenderEngine> render_engine,
         std::unique_ptr<SearchController> search, pdvu::Transmission transmission);

  /**
   * @brief Runs the application event and rendering loop.
   *
   * Initializes the terminal session, polls and routes input according to the
   * active UI mode, handles debounced terminal resizing, collects asynchronous
   * page-render results, and redraws the active mode when invalidated.
   */
  void run();  // main loop

 private:
  /**
   * @brief Wraps standard two-dimensional pixel or grid dimensions.
   */
  struct Dimensions {
    int width;
    int height;
  };

  /**
   * @brief Dimensions used to place the currently available frame.
   *
   * existing describes the source bitmap in RenderState::latest_frame. target
   * describes the desired placement in RenderState::target_state. The dimensions
   * may differ while a compatible same-page render is pending, allowing the
   * existing bitmap to provide an immediate scaled preview.
   */
  struct FrameDisplayParams {
    Dimensions existing;
    Dimensions target;
  };

  /**
   * @brief Describes the most recently requested render generation.
   *
   * The fields are updated together after a render request is dispatched. They
   * describe desired state and may differ from the bitmap in RenderState::latest_frame
   * until the matching asynchronous result is accepted.
   */
  struct RenderTarget {
    std::size_t req_id = 0;       ///< Generation ID returned for the request
    int page_num = 0;             ///< Zero-based page requested
    pdf::PageSpecs page_specs{};  ///< Scaled and rotated geometry requested
  };

  /**
   * @brief Tracks desired render state and the most recently accepted bitmap.
   *
   * target_state represents what the viewer wants next. latest_frame represents
   * the bitmap currently available to display. Their request IDs differ while a
   * render is pending. last_transmitted_req_id records which accepted bitmap has
   * already been sent to the terminal so redraws can reuse its Kitty image ID.
   */
  struct RenderState {
    RenderTarget target_state{};
    std::size_t last_transmitted_req_id =
        0;  ///< Render generation most recently transmitted to terminal
    RenderResult latest_frame =
        RenderResult{};  ///< Most recently accepted successful render available for display.
    std::optional<pdf::HighlightLayer> highlight_layer;
  };

  /**
   * @brief Reads and routes one terminal input event.
   *
   * Waits up to INPUT_POLL_RATE_MS for an event, then forwards it to the input handler
   * for the active mode.
   *
   * @return true when the active mode should be redrawn immediately.
   */
  bool process_keypress();

  /**
   * @brief Handles one input event while Browse is active.
   *
   * Applies document navigation, zoom, rotation, and pan commands, or transitions
   * to Help and GoToPage. While the minimum-size guard is visible, only q is
   * accepted and requests application shutdown.
   *
   * @param event Decoded terminal input event.
   * @return true when the current mode should be redrawn immediately.
   *
   * @note Rotation intentionally returns false so the old frame is not placed
   * immediately. The preview-compatibility guard also prevents incidental redraws
   * from combining the old bitmap with the rotated target geometry; the completed
   * render triggers the redraw instead.
   */
  bool handle_browse_input(const InputEvent& event);

  /**
   * @brief Handles one input event while Help is active.
   *
   * Pressing q requests application shutdown. Escape returns to Browse when the
   * terminal is large enough and clears the Kitty dim layer. Other events do not
   * modify state.
   *
   * @param event Decoded terminal input event.
   * @return true when the event causes a Help exit or shutdown transition.
   */
  bool handle_help_input(const InputEvent& event);

  /**
   * @brief Handles one input event while GoToPage is active.
   *
   * Delegates editing and submission to GoToPageController, returns to Browse
   * when closure is requested, and applies any target page through navigate_to_page().
   *
   * @pre The active UI mode is GoToPage.
   * @param event Decoded terminal input event.
   * @return true when the controller requests a redraw, GoToPage closes, or the page changes.
   */
  bool handle_go_to_page_input(const InputEvent& event);

  /**
   * @brief Handles one input event while Search is active.
   *
   * Delegates phase-specific input to SearchController, resolves ordinary or matching-page
   * navigation relative to the current page, and applies it through navigate_to_page().
   * Handles zoom, panning, and rotation behavior similar to Browse mode.
   * Returns to Browse when closure is requested, clearing the search session and highlights.
   *
   * @pre The active UI mode is Search.
   * @param event Decoded terminal input event.
   * @return true when the controller requests a redraw, handling PageActions requires redraws, or
   * Search closes.
   */
  bool handle_search_input(const InputEvent& event);

  /**
   * Handles ui state transitions
   * like closing and opening input bars, cleaning up overlays
   * Updates the m_ui_mode member variable.
   * @param next the next UiMode to transition to
   */
  void transition_to(viewer::UiMode next);

  /**
   * @brief Updates m_current_page to new target page. Makes a new render request if target page
   * changed.
   * @param page target page
   * @return True if page changed, else false.
   */
  bool navigate_to_page(int page);

  /**
   * @brief Moves through the supported zoom levels and requests a render when zoom changes.
   *
   * The zoom index is clamped to the available range. Viewport offsets are preserved.
   * No render is requested when the resulting zoom index is unchanged.
   *
   * @param delta Number of zoom steps to move; positive zooms in, negative zooms out.
   * @return true when zoom changed and the active mode should be redrawn immediately.
   */
  bool change_zoom(int delta);

  /**
   * @brief Restores default zoom and centered viewport offsets when zoom differs from 1.0x.
   *
   * Requests a render of the current page after resetting. If zoom is already 1.0x,
   * leaves viewport offsets unchanged and does not request a render.
   *
   * @return true when the reset was applied and the active mode should be redrawn immediately.
   */
  bool reset_zoom();

  /**
   * @brief Rotates the current page clockwise by 90 degrees and requests a new render.
   *
   * Wraps the desired rotation at 360 degrees. The existing frame remains displayed
   * until the new frame arrives because rotated preview frames are not supported.
   *
   * @return Always false to defer redraw until render completion; rotation still changes.
   */
  bool rotate_clockwise();

  /**
   * @brief Applies a directional pan command to PageView.
   *
   * @param key One of w, a, s, d or its uppercase equivalent(move by larger step).
   * @return true when the viewport offset changed and the active mode should be redrawn.
   */
  bool handle_page_pan(char key);

  /**
   * @brief Advances the shared resize debouncer and applies resize policy.
   *
   * A resize in progress invalidates the active UI so it can be redrawn using
   * the latest terminal dimensions. Once resizing settles, a new page render is
   * requested at the final dimensions, including while Help is active.
   *
   * @param debouncer Resize state (injected by the main event loop).
   * @return true when the active UI should be redrawn; otherwise false.
   */
  bool handle_resize(ResizeDebouncer& debouncer);

  /**
   * @brief Requests an asynchronous render for the desired page state.
   *
   * Reads the current terminal dimensions, page rotation, and zoom state;
   * calculates the scaled target PageSpecs; dispatches a non-blocking request to
   * the render engine; and stores the returned generation ID, page number, and
   * specs together in RenderState::target_state. Does nothing if the terminal is
   * too small or the page number is invalid.
   *
   * @param page_num Zero-based page number to render.
   */
  void request_page_render(int page_num);

  /**
   * @brief Polls the render engine for a newly completed page frame.
   *
   * Results whose request ID does not match the current RenderTarget are discarded
   * as superseded. A matching successful result replaces RenderState::latest_frame.
   * Matching render errors are displayed but are not installed. The function does
   * not decide whether the active UI mode should be redrawn.
   *
   * @return true when a new successful frame was stored; otherwise false.
   */
  bool fetch_latest_frame();

  /**
   * @brief Draws the complete presentation for the active UI mode.
   *
   * - Browse draws the page and both status bars.
   * - GoToPage and Search draws the page and top bar while reserving the bottom row for its
   * input component.
   * - Help clears and redraws its overlay using the current terminal dimensions.
   */
  void draw_for_current_mode();

  /**
   * @brief Draws the latest page frame with the requested status bars.
   *
   * While a newer compatible render is pending, draws the existing bitmap scaled
   * to the target geometry for immediate visual feedback. If the pending target
   * refers to another page or rotation, preserves the existing presentation until
   * the target frame arrives. Otherwise, composes the Kitty page placement with
   * the selected bars, writes the complete sequence to stdout, and flushes it.
   *
   * @param with_top_bar Whether to include the top status bar.
   * @param with_bottom_bar Whether to include the bottom status bar.
   */
  void draw_latest_frame(bool with_top_bar, bool with_bottom_bar);

  /**
   * @brief Builds the terminal sequence that places the latest page image.
   *
   * Calculates source cropping and target placement from the displayed bitmap
   * dimensions, desired target dimensions, terminal layout, and PageView offsets.
   * When the dimensions differ, the target crop is mapped back into source-bitmap
   * coordinates so Kitty can scale the existing image as a preview.
   *
   * @pre The caller has verified that the displayed frame and render target are
   * preview-compatible.
   *
   * @param params Existing bitmap dimensions and currently requested dimensions.
   * @return ANSI and Kitty protocol sequence for the page image.
   */
  std::string latest_frame_sequence(const FrameDisplayParams& params);

  /**
   * @brief Builds the latest page image's transmission and placement sequence.
   *
   * Positions the cursor at the shared placement origin and includes an upload
   * command when the frame's request ID differs from the last transmitted ID.
   * Otherwise, reuses the stored image. Applies the source crop and preview sizing.
   *
   * @param params Displayed bitmap dimensions and desired target dimensions.
   * @param layout Shared crop and placement geometry for the page and highlights.
   * @return ANSI and Kitty commands, or an empty string for nonpositive source dimensions.
   * @note The caller emits the sequence and updates the last transmitted request ID.
   */
  std::string page_image_sequence(const FrameDisplayParams& params,
                                  const viewer::FrameLayout& layout);

  /**
   * @brief Builds the displayed page's highlight transmission and placement sequence.
   *
   * In Search mode, synchronously queries the completed search's page matches and
   * transforms their quads using the displayed frame's scale and rotation.
   * Rebuilds the RGBA highlight buffer using shared memory when enabled and
   * supported, or a tempfile otherwise. Stores the owning buffer in
   * RenderState::highlight_layer and references its shared-memory name or tempfile
   * path in the upload command. Positions the cursor at the shared placement origin
   * and includes upload and placement commands using the page image's crop and
   * preview sizing.
   *
   * @param params Displayed bitmap dimensions and desired target dimensions.
   * @param layout Shared crop and placement geometry for the page and highlights.
   * @return ANSI and Kitty commands, or an empty string outside Search mode, for nonpositive
   * source dimensions, or when the frame's transform parameters are invalid.
   * @note The caller emits the returned sequence.
   */
  std::string highlight_sequence(const FrameDisplayParams& params,
                                 const viewer::FrameLayout& layout);

  /**
   * @brief Calculates the shared crop and placement geometry for page layers.
   *
   * Uses the current terminal size and PageView offsets, reserving two status-bar
   * rows. Maps the target crop into source-bitmap coordinates when the existing
   * frame is scaled as a preview.
   *
   * @param params Displayed bitmap dimensions and desired target dimensions.
   * @return Source and target crop rectangles, placement origin, and display size.
   */
  viewer::FrameLayout calculate_display_layout(const FrameDisplayParams& params);

  /**
   * @brief Calculates the content area's pixel dimensions from a terminal-size snapshot.
   *
   * @param ts Terminal cell counts and pixel dimensions per cell.
   * @return Pixel width across all columns and pixel height after reserving two
   * rows for the top and bottom status bars.
   */
  [[nodiscard]] Dimensions available_window(const TermSize& ts) const;

  /**
   * @brief Checks whether the displayed bitmap may be scaled as a preview of the target.
   *
   * Preview scaling is safe when both states refer to the same page and rotation.
   * Zoom level and pixel dimensions are intentionally not compared because those
   * differences are what the preview is designed to bridge.
   *
   * @return true when the existing bitmap can represent the pending target through
   * scaling and cropping; otherwise false.
   */
  [[nodiscard]] bool is_preview_compatible() const;

  // subsystems
  Terminal m_term;                           // terminal data and raw mode
  std::unique_ptr<pdf::Parser> m_parser;     // parsing pdfs
  std::unique_ptr<RenderEngine> m_renderer;  // loading page frames
  PageView m_page_view;                      // zoom and panning handling

  // current state
  viewer::UiMode m_ui_mode = viewer::UiMode::Browse;
  int m_current_page = 0;                      ///< Desired zero-based page number
  int m_total_pages = 0;                       ///< Number of pages in loaded document
  int m_rotation_degrees = 0;                  ///< Desired clockwise rotation
  bool m_running = false;                      ///< Controls main application loop
  GoToPageController m_go_to_page;             ///< Track Go To Page Ui state
  std::unique_ptr<SearchController> m_search;  ///< Track Search Ui state

  // configuration
  pdvu::Transmission m_transmission =
      pdvu::Transmission::tempfile;  ///< Selected medium after checking shared-memory support

  // Rendering state
  RenderState m_render;
};
