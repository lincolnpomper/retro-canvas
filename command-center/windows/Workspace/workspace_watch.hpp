#pragma once
#include <filesystem>
#include <functional>
#include <memory>

// Reports relevant changes after they settle. The callback runs on a worker thread.
class WorkspaceWatch {
  public:
    WorkspaceWatch(const std::filesystem::path &root, const std::filesystem::path &gameFolder,
                   std::function<void(bool)> callback);
    ~WorkspaceWatch();
    WorkspaceWatch(const WorkspaceWatch &) = delete;
    WorkspaceWatch &operator=(const WorkspaceWatch &) = delete;
    bool available() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
