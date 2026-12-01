#include "search_engine.h"

#include <optional>
#include <stop_token>
#include <vector>

#include "render/parser.h"

SearchEngine::SearchEngine(const pdf::Parser& prototype_parser)
    : m_parser(prototype_parser.duplicate()) {}

std::optional<std::vector<int>> SearchEngine::request_search(std::string_view query,
                                                             std::stop_token stop) const {
  const int pages = m_parser->num_pages();
  std::vector<int> page_hits;
  page_hits.reserve(static_cast<std::size_t>(pages));

  for (int page_num = 0; page_num < pages; ++page_num) {
    if (stop.stop_requested()) {
      return std::nullopt;
    }
    auto result = m_parser->search_page(page_num, query);
    if (result && !result->empty()) {
      page_hits.push_back(page_num);
    }
  }

  if (stop.stop_requested()) {
    return std::nullopt;
  }

  return page_hits;
}
