#include "search_controller.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <ranges>
#include <span>
#include <vector>

#include "plog/Log.h"
#include "render/parser.h"
#include "search/search_engine.h"
#include "terminal/tui.h"
#include "utils/geometry.h"
#include "utils/tempfile.h"

SearchController::SearchController(std::unique_ptr<SearchEngine> engine)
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
      return SearchInputResponse{.redraw = true};
    case TUI::InputBar::Action::Cancelled:
      return SearchInputResponse{.redraw = true, .close_search = true};
    case TUI::InputBar::Action::Submitted:
      if (m_input.value().empty()) {  // do nothing on empty inputs
        return SearchInputResponse{.redraw = true, .close_search = true};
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
        return SearchInputResponse{.redraw = true};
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
        // TODO
        PLOG_INFO << "jump to next matching page";
      }
      if (event.char_value == 'N') {
        // TODO
        PLOG_INFO << "jump to previous matching page";
      }
      break;
    case key_left_arrow:
      // TODO
      PLOG_INFO << "scroll left";
      break;
    case key_right_arrow:
      // TODO
      PLOG_INFO << "scroll right";
      break;
    default:
      break;
  }

  // Page changes may require updating the SearchInputResponse to tell viewer to change pages
  // or have the viewer provide callbacks
  return {};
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
    case SearchEngine::SearchOutcome::Completed:
      m_completed = CompletedSearch{
          .query = m_submitted_query,
          .matching_pages = std::move(result->matching_pages),
      };
      m_phase = SearchPhase::Results;
      PLOG_INFO << "Found " << m_completed->matching_pages.size() << " matching pages";
      break;

    case SearchEngine::SearchOutcome::Cancelled:
      PLOG_INFO << "Search cancelled";
      m_phase = SearchPhase::Editing;
      break;

    case SearchEngine::SearchOutcome::Failed:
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
              ts, m_completed->query, m_completed->matching_pages.size()),
          .show_cursor = false,
      };
  }

  return {};
}

Tempfile SearchController::create_highlight_layer(const geometry::PixelSize& dimensions,
                                                  const std::vector<geometry::RasterQuad>& bbox) {
  using RGBA = std::array<uint8_t, 4>;
  static constexpr RGBA yellow{255, 255, 0, 100};
  // create an empty image buffer same size as target page
  const auto pixel_count =
      static_cast<std::size_t>(dimensions.width) * static_cast<std::size_t>(dimensions.height);

  Tempfile overlay(pixel_count * sizeof(RGBA));

  auto* data = static_cast<RGBA*>(overlay.data());
  const std::span canvas(data, pixel_count);

  for (const auto& [upper_left, upper_right, lower_left, lower_right] : bbox) {
    const auto [min_x, max_x] = std::minmax({
        upper_left.x,
        upper_right.x,
        lower_left.x,
        lower_right.x,
    });
    const auto [min_y, max_y] = std::minmax({
        upper_left.y,
        upper_right.y,
        lower_left.y,
        lower_right.y,
    });

    const int x0 = std::clamp(static_cast<int>(std::floor(min_x)), 0, dimensions.width);
    const int y0 = std::clamp(static_cast<int>(std::floor(min_y)), 0, dimensions.height);
    const int x1 = std::clamp(static_cast<int>(std::ceil(max_x)), 0, dimensions.width);
    const int y1 = std::clamp(static_cast<int>(std::ceil(max_y)), 0, dimensions.height);

    if (x0 >= x1 || y0 >= y1) {
      continue;
    }

    for (int row = y0; row < y1; ++row) {
      const std::size_t offset =
          (static_cast<std::size_t>(row) * static_cast<std::size_t>(dimensions.width)) +
          static_cast<std::size_t>(x0);
      const auto count = static_cast<std::size_t>(x1 - x0);
      std::ranges::fill(canvas.subspan(offset, count), yellow);
    }
  }

  return overlay;
}
