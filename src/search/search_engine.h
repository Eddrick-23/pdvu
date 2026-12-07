#pragma once
#include <cstddef>
#include <future>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "render/parser.h"
#include "render/threadpool.h"

/**
 * @brief A simple single parser implementation for text searching in pdf pages.
 */
class SearchEngine {
 public:
  explicit SearchEngine(const pdf::Parser& prototype_parser);
  ~SearchEngine();

  using RequestId = std::size_t;
  /**
   * @brief Cancels any running search and triggers a new async search. Use get_result to
   * retrieve the completed search results.
   * @param query text to search for
   * @return A request id to match with SearchCompletion result
   */
  RequestId request_search(std::string query);

  /**
   * @brief cancels any currently running search
   */
  void cancel_search();

  enum class SearchOutcome { Completed, Cancelled, Failed };

  /**
   * @brief Contains completed search results and search outcome status
   */
  struct SearchCompletion {
    RequestId id;
    SearchOutcome outcome;
    std::vector<int> matching_pages;  ///< Only meaningful for SearchOutcome::Completed
    std::string error_info;           ///< Only meaningful for SearchOutcome::Failed
  };

  /**
   * @brief Consume the latest search result
   * @return An optional containing search result and status. Returns std::nullopt if search is
   * still running.
   */
  std::optional<SearchCompletion> get_result();

 private:
  /**
   * @brief Search entire document for query string.
   * @param query query text to search for.
   * @param stop stop token used to request cancellation.
   * @returns An optional containing matching zero-based paged indices. The vector is
   * empty when no matches are found. Returns std::nullopt if cancelled.
   *
   * @note Pages that fail to search are skipped
   * @note Cancellation is checked between pages and after the final page.
   * An in-progress search is not interrupted.
   */
  [[nodiscard]] std::optional<std::vector<int>> search_document(std::string_view query,
                                                                std::stop_token stop) const;
  std::unique_ptr<pdf::Parser> m_parser;

  RequestId m_req_id = 0;  // protected by shared-state mutex
  std::stop_source m_search_stop;
  std::future<SearchCompletion> m_result;

  // declare last since it depends on other fields above
  ThreadPool m_pool{1};
};