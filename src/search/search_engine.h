#pragma once
#include <optional>
#include <stop_token>
#include <vector>

#include "render/parser.h"

/**
 * @brief A simple single parser implementation for text searching in pdf pages.
 */
class SearchEngine {
 public:
  explicit SearchEngine(const pdf::Parser& prototype_parser);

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
  [[nodiscard]] std::optional<std::vector<int>> request_search(std::string_view query,
                                                               std::stop_token stop) const;

 private:
  std::unique_ptr<pdf::Parser> m_parser;
};