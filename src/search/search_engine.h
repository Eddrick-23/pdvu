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
   * @param query query string.
   * @param stop stop token to cancel search.
   * @returns std::optional<std::vector<int>> containing pages with query hits.
   */
  [[nodiscard]] std::optional<std::vector<int>> request_search(std::string_view query,
                                                               std::stop_token stop) const;

 private:
  std::unique_ptr<pdf::Parser> m_parser;
};