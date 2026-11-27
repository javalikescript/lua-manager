#pragma once

#include "pch.h"

#include "LuaTask.h"

namespace luamanager {

namespace core = winrt::Windows::UI::Core;
namespace xaml = winrt::Windows::UI::Xaml;
namespace controls = winrt::Windows::UI::Xaml::Controls;

class MainPage : public std::enable_shared_from_this<MainPage> {
 public:
  struct LuaEntry {
    explicit LuaEntry(std::shared_ptr<LuaTask> const& script) : task(script) {}

    void ApplyStatus(LuaTask::Status status, std::wstring const& detail);

    std::shared_ptr<LuaTask> task;
    controls::Grid panel{nullptr};
    controls::TextBlock nameText{nullptr};
    controls::TextBlock detailText{nullptr};
    controls::TextBlock statusText{nullptr};
    controls::Button toggleButton{nullptr};
    controls::Button removeButton{nullptr};
    bool removed = false;
  };

  MainPage();

  xaml::UIElement Root() const { return root_; }
  void WireEvents();
  void StopAll();

 private:
  void BuildUi();
  void ApplySystemChrome();
  void ApplyVisibleBounds();
  void ShowStatus(winrt::hstring const& text);
  void AddLua();
  winrt::fire_and_forget AddLuaAsync();
  std::shared_ptr<LuaEntry> AddEntry(std::shared_ptr<LuaTask> const& task);
  void ToggleEntry(std::shared_ptr<LuaEntry> const& entry);
  void RemoveEntry(std::shared_ptr<LuaEntry> const& entry);
  void RefreshEmptyState();

  controls::Grid root_{nullptr};
  controls::Button addButton_{nullptr};
  controls::ScrollViewer listScroll_{nullptr};
  controls::StackPanel entriesPanel_{nullptr};
  controls::TextBlock emptyText_{nullptr};
  controls::TextBlock statusText_{nullptr};
  core::CoreDispatcher uiDispatcher_{nullptr};
  std::vector<std::shared_ptr<LuaEntry>> entries_;
};

}  // namespace luamanager
