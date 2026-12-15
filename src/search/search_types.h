#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace search {

using RequestId = std::size_t;

enum class SearchOutcome {
  Completed,
  Cancelled,
  Failed,
};

struct SearchCompletion {
  RequestId id;
  SearchOutcome outcome;
  std::vector<int> matching_pages;
  std::string error_info;
};

}  // namespace search