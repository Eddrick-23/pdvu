#pragma once
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

#include "parser.h"
#include "utils/lru_cache.h"
#include "utils/shm.h"
#include "utils/tempfile.h"
#include "utils/threadpool.h"
#include "utils/transmission.h"

struct PageDetails {
  int page_num;
  float zoom;
  int rotation_degrees;
  bool operator==(const PageDetails& other) const {
    constexpr double rel_eps = 1e-9;
    return page_num == other.page_num && rotation_degrees == other.rotation_degrees &&
           std::fabs(other.zoom - zoom) <= rel_eps * std::max(other.zoom, zoom);
  }
};

struct PageCacheData {
  pdvu::Transmission transmission = pdvu::Transmission::tempfile;
  std::shared_ptr<SharedMemory> shm_data;
  std::shared_ptr<Tempfile> tempfile_data;

  pdf::PageSpecs rendered_page_specs{};
};

struct RenderRequest {
  int page_num;
  float zoom;
  pdf::PageSpecs scaled_page_specs;  ///< Geometry requested by viewer
  size_t req_id;  ///< id tagged to this request. Matching result is tagged to same id.
  pdvu::Transmission transmission = pdvu::Transmission::tempfile;
};

struct RenderResult {
  size_t req_id;
  int page_num;
  pdf::PageSpecs rendered_page_specs;
  std::string error_message;  // empty if successful
  int render_time_ms;
  std::string path_to_data;
  pdvu::Transmission transmission = pdvu::Transmission::tempfile;
};

class RenderEngine {
 public:
  RenderEngine(const pdf::Parser& prototype_parser, int n_threads, bool use_cache);
  ~RenderEngine();

  // main thread calls to request a page
  std::size_t request_page(int page_num, float zoom, pdf::PageSpecs,
                           pdvu::Transmission transmission);
  // main thread calls to check if a result is ready
  std::optional<RenderResult> get_result();

 private:
  void coordinator_loop();
  void dispatch_page_write(const RenderRequest& req);
  void cache_page(const RenderRequest& req, const RenderResult& res,
                  const std::shared_ptr<SharedMemory>& shm,
                  const std::shared_ptr<Tempfile>& tempfile);

  std::optional<PageCacheData> try_page_cache(const RenderRequest& req,
                                              std::shared_ptr<SharedMemory>& shm_ptr,
                                              std::shared_ptr<Tempfile>& tempfile_ptr);

  std::optional<pdf::DisplayListHandle> fetch_display_list(int page_num);

  // core
  std::unique_ptr<pdf::Parser> parser;                       // thread local parser
  std::vector<std::unique_ptr<pdf::Parser>> worker_parsers;  // separate parsers for rendering work
  std::thread worker;                                        // coordinator thread
  std::atomic<bool> running = true;
  std::atomic<size_t> current_req_id = 0;

  // threadpool for heavy work
  int n_threads_;
  std::unique_ptr<ThreadPool> thread_pool;

  // thread safety and synchronisation
  std::mutex state_mutex;  // shared between cv_worker and actual worker
  std::condition_variable cv_worker;

  // We use a single optional for input to automatically "drop" older frames
  std::optional<RenderRequest> pending_request;

  // variable to keep track of latest result;
  std::optional<RenderResult> latest_result;
  std::shared_ptr<SharedMemory> current_shm;
  std::shared_ptr<Tempfile> current_tempfile;

  bool use_cache = true;
  // lru_cache to cache heavy display lists
  const int dlist_cache_size = 10;
  const std::chrono::milliseconds dlist_cache_time_limit = std::chrono::milliseconds(100);
  LRUCache<int, pdf::DisplayListHandle> dlist_cache =
      LRUCache<int, pdf::DisplayListHandle>(static_cast<size_t>(dlist_cache_size));

  // lru_cache to cache heavy pages
  const int page_cache_size = 10;
  const std::chrono::milliseconds page_cache_time_limit = std::chrono::milliseconds(100);
  LRUCache<PageDetails, PageCacheData> page_cache =
      LRUCache<PageDetails, PageCacheData>(static_cast<size_t>(page_cache_size));
};
