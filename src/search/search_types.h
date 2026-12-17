#pragma once

#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

namespace search {

/// Identifies a submitted search so callers can match its completion to the request.
using RequestId = std::size_t;

/// Final status of a search request.
enum class SearchOutcome {
  Completed,  ///< Search finished; matching pages may be empty.
  Cancelled,  ///< Search was cancelled before its results were delivered.
  Failed,     ///< Search failed; error_info describes the failure.
};

/// Completion of a search request, including its status and any results or error.
struct SearchCompletion {
  RequestId id;           ///< ID returned when the search was submitted.
  SearchOutcome outcome;  ///< Final status of the request.

  /// Sorted, unique zero-based page indices; meaningful only for Completed.
  /// Empty when a completed search found no matches.
  std::vector<int> matching_pages;
  std::chrono::nanoseconds elapsed{};  ///< Time taken to search document.
  std::string error_info;              ///< Failure description; meaningful only for Failed.
};

}  // namespace search
