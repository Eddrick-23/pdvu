#pragma once

#include <optional>
#include <string>

#include "search_types.h"

class ISearchEngine {
 public:
  virtual ~ISearchEngine() = default;

  /**
   * @brief Cancels any running search and triggers a new async search. Use get_result to
   * retrieve the completed search results.
   * @param query text to search for
   * @return A request id to match with SearchCompletion result
   */
  virtual search::RequestId request_search(std::string query) = 0;

  /**
   * @brief cancels any currently running search
   */
  virtual void cancel_search() = 0;

  /**
   * @brief Consume the latest search result
   * @return An optional containing search result and status. Returns std::nullopt if search is
   * still running.
   */
  virtual std::optional<search::SearchCompletion> get_result() = 0;
};