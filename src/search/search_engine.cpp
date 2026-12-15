#include "search_engine.h"

#include <chrono>
#include <future>
#include <optional>
#include <stop_token>
#include <vector>

#include "render/parser.h"
#include "search_types.h"
#include "utils/threadpool.h"

using search::RequestId;
using search::SearchCompletion;
using search::SearchOutcome;

SearchEngine::SearchEngine(const pdf::Parser& prototype_parser)
    : m_parser(prototype_parser.duplicate()) {}

SearchEngine::~SearchEngine() { m_search_stop.request_stop(); }

void SearchEngine::cancel_search() { m_search_stop.request_stop(); }

RequestId SearchEngine::request_search(std::string query) {
  using namespace search;
  cancel_search();

  m_search_stop = std::stop_source{};
  const auto token = m_search_stop.get_token();
  const RequestId id = m_req_id++;

  auto task = [this, id, token, query = std::move(query)]() -> SearchCompletion {
    try {
      auto result = search_document(query, token);
      if (!result) {
        return SearchCompletion{
            .id = id,
            .outcome = SearchOutcome::Cancelled,
            .matching_pages = {},
            .error_info = {},
        };
      }

      return SearchCompletion{
          .id = id,
          .outcome = SearchOutcome::Completed,
          .matching_pages = std::move(*result),
          .error_info = {},
      };
    } catch (const std::exception& e) {
      return SearchCompletion{
          .id = id,
          .outcome = SearchOutcome::Failed,
          .matching_pages = {},
          .error_info = {e.what()},
      };
    } catch (...) {
      return SearchCompletion{
          .id = id,
          .outcome = SearchOutcome::Failed,
          .matching_pages = {},
          .error_info = {"Unknown search error"},
      };
    }
  };

  m_result = m_pool.submit(std::move(task));
  return id;
}

std::optional<SearchCompletion> SearchEngine::get_result() {
  if (!m_result.valid()) {
    return std::nullopt;
  }

  if (m_result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
    return std::nullopt;
  }

  auto completion = m_result.get();

  if (m_search_stop.stop_requested()) {
    completion.outcome = SearchOutcome::Cancelled;
    completion.matching_pages.clear();
    completion.error_info.clear();
  }

  return completion;
}

std::optional<std::vector<int>> SearchEngine::search_document(std::string_view query,
                                                              std::stop_token stop) const {
  const int pages = m_parser->num_pages();
  std::vector<int> page_hits;
  page_hits.reserve(static_cast<std::size_t>(pages));

  for (int page_num = 0; page_num < pages; ++page_num) {
    if (stop.stop_requested()) {
      return std::nullopt;
    }

    // TODO may want to optimise parser to expose a lighter check_page -> bool api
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
