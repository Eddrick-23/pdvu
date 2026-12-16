#include "viewer.h"

#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <format>
#include <optional>
#include <print>
#include <string_view>
#include <utility>

#include "frame_layout.h"
#include "plog/Log.h"
#include "render/highlight_layer.h"
#include "render/parser.h"
#include "render/pdf_constants.h"
#include "terminal/kitty.h"
#include "terminal/terminal.h"
#include "terminal/tui.h"
#include "utils/logging.h"
#include "utils/profiling.h"
#include "utils/ram_usage.h"
#include "utils/resize_debouncer.h"
#include "utils/shm.h"
#include "utils/tempfile.h"

namespace {  // utility functions and constants
// UI and timing constants
constexpr int RESIZE_DEBOUNCE_MS = 75;  // Milliseconds to wait after terminal resize
constexpr int INPUT_POLL_RATE_MS = 16;  // ~60 FPS for responsive main loop input
constexpr float PAN_STEP_RATIO = 0.1F;  // 10% of viewport shifted per pan keypress

std::string top_status_bar_with_stats(const TermSize& ts, const RenderResult& latest_frame,
                                      const std::string& doc_name, int page, int total_pages) {
  std::size_t mem_bytes = ram_usage::getCurrentRSS();
  double mem_usage_mb = static_cast<double>(mem_bytes) / (1024.0 * 1024.0);
  std::string stats = std::to_string(latest_frame.render_time_ms) +
                      std::format("ms {} ", TUI::symbols::box_single_line.at(179)) +
                      std::format("{:.1f}MB", mem_usage_mb);
  return TUI::top_status_bar(ts, doc_name, std::format("{}/{}", page + 1, total_pages), stats);
}
std::string bottom_bar(const TermSize& ts, float current_zoom_level, int rotation) {
  return TUI::bottom_status_bar(ts, current_zoom_level, rotation);
}

constexpr int KITTY_SLOT_ID = 1;
constexpr int HIGHLIGHT_SLOT_ID = KITTY_SLOT_ID + 1;
}  // namespace

Viewer::Viewer(std::unique_ptr<pdf::Parser> main_parser,
               std::unique_ptr<RenderEngine> render_engine,
               std::unique_ptr<SearchController> search, pdf::Transmission transmission)
    : m_parser(std::move(main_parser)),
      m_renderer(std::move(render_engine)),
      m_search(std::move(search)) {
  ZoneScopedN("Viewer setup");
  m_total_pages = m_parser->num_pages();
  m_shm_supported = transmission == pdf::Transmission::shm && Shm::is_shm_supported();
}

void Viewer::run() {
  m_running = true;
  {
    ZoneScopedN("Terminal setup");
    terminal::enter_alt_screen();
    terminal::hide_cursor();
    m_term.enter_raw_mode();
    m_term.setup_signal_handlers();
  }
  m_term.was_resized();  // force fetch initial sizes and set flag to 0
  request_page_render(m_current_page);
  draw_for_current_mode();  // force draw guard message if start dimensions too small

  auto debouncer = ResizeDebouncer(RESIZE_DEBOUNCE_MS);
  while (m_running && !static_cast<bool>(Terminal::quit_requested)) {
    bool need_redraw = false;

    need_redraw |= process_keypress();
    need_redraw |= handle_resize(debouncer);

    if (!m_running) {
      break;
    }

    // TODO need to use this to draw highlights in the future
    need_redraw |= m_ui_mode == viewer::UiMode::Search && m_search->update();

    if (fetch_latest_frame()) {
      const auto policy = viewer::presentation_for(m_ui_mode);
      need_redraw |= policy.redraw_on_page_frame;
    }

    if (need_redraw) {
      draw_for_current_mode();
    }
  }
}

bool Viewer::process_keypress() {
  const auto event = m_term.read_input(INPUT_POLL_RATE_MS);  // 60fps

  if (TUI::is_window_too_small(m_term.get_terminal_size())) {
    if (event.key == key_char && event.char_value == 'q') {
      m_running = false;
    }
    return false;
  }

  switch (m_ui_mode) {
    case viewer::UiMode::Browse:
      return handle_browse_input(event);
    case viewer::UiMode::Help:
      return handle_help_input(event);
    case viewer::UiMode::GoToPage:
      return handle_go_to_page_input(event);
    case viewer::UiMode::Search:
      return handle_search_input(event);
  }
  return false;
}

bool Viewer::handle_browse_input(const InputEvent& event) {
  static constexpr std::string_view pan_keys = "wWaAsSdD";
  if (m_ui_mode != viewer::UiMode::Browse) {  // TODO use assertions instead?
    PLOG_ERROR << "handle_browse_input being called when ui_mode is not browse";
    return false;
  }

  auto [key, char_value] = event;
  if (key == key_none) {
    return false;
  }

  switch (key) {
    case key_right_arrow:
      return navigate_to_page(m_current_page + 1);
    case key_left_arrow:
      return navigate_to_page(m_current_page - 1);
    case key_char:
      if (char_value == 'q') {  // quit
        m_running = false;
        return false;
      }
      if (char_value == '?') {
        transition_to(viewer::UiMode::Help);
        return true;
      }
      if (char_value == 'g') {
        transition_to(viewer::UiMode::GoToPage);
        // redraw through main loop
        return m_running;
      }
      if (char_value == '/') {
        transition_to(viewer::UiMode::Search);
        // redraw through main loop
        return m_running;
      }
      if (char_value == 'z') {  // reset zoom and crop offsets
        return reset_zoom();
      }
      if (char_value == '=' || char_value == '+') {  // zoom in
        return change_zoom(1);
      }
      if (char_value == '-' || char_value == '_') {  // zoom out
        return change_zoom(-1);
      }
      if (char_value == 'r') {
        return rotate_clockwise();
      }
      if (pan_keys.contains(char_value)) {  // handle panning
        return handle_page_pan(char_value);
      }
      return false;  // any un-supported key return false;
    default:         // do nothing for the rest
      return false;
  }
}

bool Viewer::handle_help_input(const InputEvent& event) {
  if (m_ui_mode != viewer::UiMode::Help) {  // TODO use assertions instead?
    PLOG_ERROR << "handle_help_input called when ui_mode is not Help";
    return false;
  }

  if (event.key == key_char && event.char_value == 'q') {
    m_running = false;
    return true;
  }

  if (event.key == key_escape) {
    transition_to(viewer::UiMode::Browse);
    return true;
  }
  return false;
}

bool Viewer::handle_go_to_page_input(const InputEvent& event) {
  auto [_, redraw, close_go_to_page, target_page] = m_go_to_page.handle_input(event, m_total_pages);
  if (close_go_to_page) {
    transition_to(viewer::UiMode::Browse);
  }
  const bool page_changed = target_page ? navigate_to_page(*target_page) : false;
  return redraw || close_go_to_page || page_changed;
}

bool Viewer::handle_search_input(const InputEvent& event) {
  auto [_, redraw, close_search, action] = m_search->handle_input(event);
  bool page_action_redraw = false;
  switch (action) {
    case SearchController::PageAction::None:
      break;
    case SearchController::PageAction::PreviousPage: {
      page_action_redraw = navigate_to_page(m_current_page - 1);
      break;
    }
    case SearchController::PageAction::NextPage: {
      page_action_redraw = navigate_to_page(m_current_page + 1);
      break;
    }
    case SearchController::PageAction::PreviousMatchingPage: {
      page_action_redraw = navigate_to_page(m_search->find_previous_matching_page(m_current_page));
      break;
    }
    case SearchController::PageAction::NextMatchingPage: {
      page_action_redraw = navigate_to_page(m_search->find_next_matching_page(m_current_page));
      break;
    }
    case SearchController::PageAction::ZoomIn: {
      page_action_redraw = change_zoom(1);
      break;
    }
    case SearchController::PageAction::ZoomOut: {
      page_action_redraw = change_zoom(-1);
      break;
    }
    case SearchController::PageAction::ResetZoom: {
      page_action_redraw = reset_zoom();
      break;
    }
    case SearchController::PageAction::PanUp: {
      page_action_redraw = handle_page_pan('w');
      break;
    }
    case SearchController::PageAction::PanUpLarge: {
      page_action_redraw = handle_page_pan('W');
      break;
    }
    case SearchController::PageAction::PanDown: {
      page_action_redraw = handle_page_pan('s');
      break;
    }
    case SearchController::PageAction::PanDownLarge: {
      page_action_redraw = handle_page_pan('S');
      break;
    }
    case SearchController::PageAction::PanLeft: {
      page_action_redraw = handle_page_pan('a');
      break;
    }
    case SearchController::PageAction::PanLeftLarge: {
      page_action_redraw = handle_page_pan('A');
      break;
    }
    case SearchController::PageAction::PanRight: {
      page_action_redraw = handle_page_pan('d');
      break;
    }
    case SearchController::PageAction::PanRightLarge: {
      page_action_redraw = handle_page_pan('D');
      break;
    }
    case SearchController::PageAction::RotateClockwise: {
      page_action_redraw = rotate_clockwise();
      break;
    }
  }
  if (close_search) {
    transition_to(viewer::UiMode::Browse);
  }
  return redraw || page_action_redraw || close_search;
}

void Viewer::transition_to(viewer::UiMode next) {
  if (m_ui_mode == next) {
    return;
  }

  switch (m_ui_mode) {
    case viewer::UiMode::Browse:
      break;
    case viewer::UiMode::GoToPage:
      m_go_to_page.leave();
      break;
    case viewer::UiMode::Help:
      std::print("{}", kitty::clear_dim_layer());
      break;
    case viewer::UiMode::Search:
      std::print("{}", kitty::hide_image_placement(HIGHLIGHT_SLOT_ID));
      m_search->leave();
      break;
  }

  m_ui_mode = next;

  switch (next) {
    case viewer::UiMode::Browse:
    case viewer::UiMode::Help:
      break;
    case viewer::UiMode::GoToPage:
      m_go_to_page.enter();
      break;
    case viewer::UiMode::Search:
      m_search->enter();
      break;
  }
}

bool Viewer::navigate_to_page(int page) {
  if (page < 0 || page >= m_total_pages || page == m_current_page) {
    return false;
  }
  m_current_page = page;
  request_page_render(m_current_page);
  return true;
}

bool Viewer::change_zoom(int delta) {
  const bool zoom_changed = m_page_view.change_zoom_index(delta);
  if (zoom_changed) {
    request_page_render(m_current_page);
  }
  return zoom_changed;
}

bool Viewer::reset_zoom() {
  if (m_page_view.current_zoom() != 1.0) {
    m_page_view.reset_offsets_to_default();
    m_page_view.reset_zoom_to_default();
    request_page_render(m_current_page);
    return true;
  }
  return false;
}

bool Viewer::rotate_clockwise() {
  m_rotation_degrees = (m_rotation_degrees + 90) % 360;
  request_page_render(m_current_page);
  return false;  // no existing support for rotated preview frames
}

bool Viewer::handle_page_pan(char key) {
  bool viewport_changed = false;
  const float factor = (std::isupper(key) != 0) ? 2 : 1;
  key = static_cast<char>(std::tolower(static_cast<unsigned char>(key)));
  switch (key) {
    case 'w':  // pan up
      viewport_changed = m_page_view.update_viewport(0, -PAN_STEP_RATIO * factor);
      break;
    case 'a':  // pan left
      viewport_changed = m_page_view.update_viewport(-PAN_STEP_RATIO * factor, 0);
      break;
    case 's':  // pan down
      viewport_changed = m_page_view.update_viewport(0, PAN_STEP_RATIO * factor);
      break;
    case 'd':  // pan right
      viewport_changed = m_page_view.update_viewport(PAN_STEP_RATIO * factor, 0);
      break;
    default:  // do nothing for the rest
      break;
  }

  return viewport_changed;
}

bool Viewer::handle_resize(ResizeDebouncer& debouncer) {
  const ResizeState state = debouncer.poll(m_term.was_resized(), std::chrono::steady_clock::now());
  switch (state) {
    case ResizeState::Idle:
      return false;
    case ResizeState::Resizing:
      return true;
    case ResizeState::Settled:
      // keep mode independent. If help is open, render the resized page in the background
      // so it is ready when the help page closes.
      request_page_render(m_current_page);
      return true;
  }

  return false;
}

void Viewer::request_page_render(int page_num) {
  const TermSize ts = m_term.get_terminal_size();
  if (TUI::is_window_too_small(ts)) {
    return;  // draw_latest_frame handles showing of the guard message
  }
  if (const auto specs = m_parser->page_specs(page_num)) {
    auto target_specs = specs->rotate_quarter_clockwise(m_rotation_degrees / 90);
    // ts.height - 2 due to rows taken by top and bottom bar
    const float zoom_factor = TUI::calculate_zoom_factor(ts,
                                                         target_specs,
                                                         {
                                                             .cols = ts.columns,
                                                             .rows = ts.rows - 2,
                                                         },
                                                         m_page_view.current_zoom());
    target_specs = target_specs.scale(zoom_factor);
    const std::size_t req_id = m_renderer->request_page(
        page_num, zoom_factor, target_specs, m_shm_supported ? "shm" : "tempfile");
    m_render.target_state = {
        .req_id = req_id,
        .page_num = page_num,
        .page_specs = target_specs,
    };
  }
}

bool Viewer::fetch_latest_frame() {
  std::optional<RenderResult> result_opt = m_renderer->get_result();
  if (!result_opt) {
    return false;
  }
  auto& result = result_opt.value();
  // ignore results superseded by a newer render request
  if (result.req_id != m_render.target_state.req_id) {
    return false;
  }
  if (!result.error_message.empty()) {  // check if there was a render error
    const TermSize ts = m_term.get_terminal_size();
    const int error_message_length = static_cast<int>(std::ssize(result.error_message));
    std::print(
        "{}",
        TUI::add_centered(ts.rows / 2, ts.columns, result.error_message, error_message_length));
    std::fflush(stdout);
    return false;
  }
  m_render.latest_frame = std::move(result_opt.value());  // store latest frame
  return true;
}

void Viewer::draw_for_current_mode() {
  const auto policy = viewer::presentation_for(m_ui_mode);
  const auto ts = m_term.get_terminal_size();
  const bool window_too_small = TUI::is_window_too_small(ts);

  if (window_too_small) {
    std::print("{}", TUI::guard_message(ts));
    terminal::hide_cursor();
    std::fflush(stdout);
    return;
  }

  bool show_cursor = policy.show_input_cursor;

  switch (m_ui_mode) {
    case viewer::UiMode::Browse:
      draw_latest_frame(true, policy.show_bottom_status_bar);
      break;
    case viewer::UiMode::GoToPage: {
      draw_latest_frame(true, policy.show_bottom_status_bar);
      const auto go_to_page_presentation = m_go_to_page.presentation(ts);
      std::print("{}", go_to_page_presentation.bottom_bar_sequence);
      std::fflush(stdout);
      show_cursor &= go_to_page_presentation.show_cursor;
      break;
    }
    case viewer::UiMode::Help: {
      std::string sequence;
      sequence += terminal::reset_screen_and_cursor_string();
      sequence += kitty::clear_dim_layer();
      sequence += TUI::help_overlay(ts);

      std::print("{}", sequence);
      std::fflush(stdout);
      break;
    }
    case viewer::UiMode::Search: {
      draw_latest_frame(true, policy.show_bottom_status_bar);
      const auto search_presentation = m_search->presentation(ts);
      std::print("{}", search_presentation.bottom_bar_sequence);
      std::fflush(stdout);
      show_cursor &= search_presentation.show_cursor;
      break;
    }
  }

  if (show_cursor) {
    terminal::show_cursor();
  } else {
    terminal::hide_cursor();
  }
}

void Viewer::draw_latest_frame(bool with_top_bar, bool with_bottom_bar) {
  const TermSize ts = m_term.get_terminal_size();

  const bool preview_pending = m_render.latest_frame.req_id != m_render.target_state.req_id;
  if (preview_pending && !is_preview_compatible()) {
    return;  // Keep existing frame until new frame arrives.
  }

  const auto& source_specs = m_render.latest_frame.rendered_page_specs;
  const auto& target_specs = m_render.target_state.page_specs;
  std::string sequence = latest_frame_sequence({
      .existing =
          {
              .width = source_specs.width,
              .height = source_specs.height,
          },
      .target =
          {
              .width = target_specs.width,
              .height = target_specs.height,
          },
  });

  if (with_top_bar) {
    sequence += top_status_bar_with_stats(
        ts, m_render.latest_frame, m_parser->get_document_name(), m_current_page, m_total_pages);
  }

  if (with_bottom_bar) {
    sequence += bottom_bar(ts, m_page_view.current_zoom(), m_rotation_degrees);
  }

  // flush and display
  std::print("{}", sequence);
  std::fflush(stdout);

  if (source_specs.width > 0 && source_specs.height > 0) {
    m_render.last_transmitted_req_id = m_render.latest_frame.req_id;
  }
}

std::string Viewer::latest_frame_sequence(const FrameDisplayParams& params) {
  const auto [existing_width, existing_height] = params.existing;
  if (existing_width <= 0 || existing_height <= 0) {
    return "";
  }

  std::string sequence;
  // prepare screen and cursor
  sequence += terminal::reset_screen_and_cursor_string();

  const auto frame_layout = calculate_display_layout(params);

  sequence += page_image_sequence(params, frame_layout);
  sequence += highlight_sequence(params, frame_layout);

  return sequence;
}

std::string Viewer::page_image_sequence(const FrameDisplayParams& params,
                                        const viewer::FrameLayout& layout) {
  const auto [existing_width, existing_height] = params.existing;

  if (existing_width <= 0 || existing_height <= 0) {
    return "";
  }

  std::string sequence;

  const bool need_transmit = m_render.last_transmitted_req_id != m_render.latest_frame.req_id;

  sequence += terminal::move_cursor(layout.placement_origin.row, layout.placement_origin.col);

  // Pin only one axis so Kitty preserves the crop's aspect ratio.
  // Native frames remain unpinned to avoid resampling.
  const int pin_cols = 0;
  // Pin due to top and bottom bars
  const int pin_rows = layout.source_matches_target ? 0 : layout.placement_rows;

  sequence += kitty::get_image_sequence(
      m_render.latest_frame.path_to_data,
      KITTY_SLOT_ID,
      {.width = existing_width, .height = existing_height},
      {.width = layout.source_crop_rect.x, .height = layout.source_crop_rect.y},
      {.width = layout.source_crop_rect.width, .height = layout.source_crop_rect.height},
      m_shm_supported ? kitty::transmission::shm : kitty::transmission::tempfile,
      need_transmit,
      pin_cols,
      pin_rows);

  return sequence;
}

std::string Viewer::highlight_sequence(const FrameDisplayParams& params,
                                       const viewer::FrameLayout& layout) {
  const auto [existing_width, existing_height] = params.existing;

  if (m_ui_mode != viewer::UiMode::Search || existing_width <= 0 || existing_height <= 0) {
    return "";
  }

  std::string sequence;

  // Pin only one axis so Kitty preserves the crop's aspect ratio.
  // Native frames remain unpinned to avoid resampling.
  const int pin_cols = 0;
  // Pin due to top and bottom bars
  const int pin_rows = layout.source_matches_target ? 0 : layout.placement_rows;

  const auto& frame = m_render.latest_frame;
  const auto& specs = frame.rendered_page_specs;
  const float base_width = specs.base_x1 - specs.base_x0;

  const auto rotation = pdf::PageRasterTransform::quarter_turn_from_degrees(specs.rotation);

  if (base_width > 0 && rotation) {
    const float render_zoom = specs.acc_width / base_width;
    const pdf::PageRasterTransform transform(
        render_zoom, *rotation, {.width = specs.width, .height = specs.height});

    const auto page_quads = m_search->highlights_for_page(*m_parser, frame.page_num);

    std::vector<geometry::RasterQuad> raster_quads;
    raster_quads.reserve(page_quads.size());

    for (const auto& quad : page_quads) {
      raster_quads.push_back(transform.to_raster(quad));
    }

    m_render.highlight_layer = pdf::render_highlight_layer(
        {
            .width = existing_width,
            .height = existing_height,
        },
        raster_quads,
        m_shm_supported ? pdf::Transmission::shm : pdf::Transmission::tempfile);

    sequence += terminal::move_cursor(layout.placement_origin.row, layout.placement_origin.col);
    std::string path;
    if (auto* tf = std::get_if<Tempfile>(&*m_render.highlight_layer)) {
      path = tf->path();
    } else if (auto* shm = std::get_if<SharedMemory>(&*m_render.highlight_layer)) {
      path = shm->name();
    }
    sequence += kitty::get_highlight_sqeuence(
        path,
        HIGHLIGHT_SLOT_ID,
        {.width = existing_width, .height = existing_height},
        {.width = layout.source_crop_rect.x, .height = layout.source_crop_rect.y},
        {.width = layout.source_crop_rect.width, .height = layout.source_crop_rect.height},
        m_shm_supported ? kitty::transmission::shm : kitty::transmission::tempfile,
        true,
        pin_cols,
        pin_rows);
  } else {
    PLOG_ERROR << "Invalid zoom or error in calculating correct rotation angle";
  }

  return sequence;
}

viewer::FrameLayout Viewer::calculate_display_layout(const FrameDisplayParams& params) {
  const auto ts = m_term.get_terminal_size();
  const auto [existing_width, existing_height] = params.existing;
  const auto [target_width, target_height] = params.target;

  // 2 rows taken by top and bottom bar
  // start drawing from row 2 due to row 1 being taken by top bar.
  const TUI::ContentArea area = {
      .cols = ts.columns,
      .rows = ts.rows - 2,
      .start_row = 2,
      .start_col = 1,
  };
  const auto [width, height] = available_window(ts);
  const auto target_crop_window = m_page_view.calculate_crop_window(target_width,
                                                                    target_height,
                                                                    {
                                                                        .max_width_pixels = width,
                                                                        .max_height_pixels = height,
                                                                    });
  const auto frame_layout = viewer::calculate_frame_layout(
      {
          .width = existing_width,
          .height = existing_height,
      },
      {
          .width = target_width,
          .height = target_height,
      },
      target_crop_window,
      ts,
      area);
  return frame_layout;
}

Viewer::Dimensions Viewer::available_window(const TermSize& ts) const {
  return Dimensions{
      .width = ts.columns * ts.cell_pixel_width,
      .height = (ts.rows - 2) * ts.cell_pixel_height,
  };
}

bool Viewer::is_preview_compatible() const {
  const auto& displayed = m_render.latest_frame;
  const auto& target = m_render.target_state;

  return displayed.page_num == target.page_num &&
         displayed.rendered_page_specs.rotation == target.page_specs.rotation;
}
