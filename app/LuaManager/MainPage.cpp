#include "pch.h"

#include <string_view>

#include "Log.h"
#include "MainPage.h"

using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Foundation::Metadata;
using namespace winrt::Windows::UI;
using namespace winrt::Windows::UI::Core;
using namespace winrt::Windows::UI::ViewManagement;
using namespace winrt::Windows::UI::Xaml;
using namespace winrt::Windows::UI::Xaml::Controls;
using namespace winrt::Windows::UI::Xaml::Media;

namespace luamanager {
namespace {

Color Bg() { return ColorHelper::FromArgb(255, 26, 26, 31); }
Color HeaderBg() { return ColorHelper::FromArgb(255, 35, 35, 42); }
Color RowBg() { return ColorHelper::FromArgb(255, 44, 44, 52); }
Color RowRunningBg() { return ColorHelper::FromArgb(255, 58, 43, 34); }
Color ButtonBg() { return ColorHelper::FromArgb(255, 68, 68, 78); }
Color Fg() { return ColorHelper::FromArgb(255, 245, 245, 248); }
Color MutedFg() { return ColorHelper::FromArgb(255, 176, 176, 186); }
Color Accent() { return ColorHelper::FromArgb(255, 224, 108, 31); }
Color ErrorFg() { return ColorHelper::FromArgb(255, 255, 122, 122); }

SolidColorBrush Brush(Color color) {
  SolidColorBrush brush;
  brush.Color(color);
  return brush;
}

Button MakeButton(hstring const& label) {
  Button button;
  button.Content(box_value(label));
  button.Background(Brush(ButtonBg()));
  button.Foreground(Brush(Fg()));
  button.BorderThickness(ThicknessHelper::FromUniformLength(0));
  button.Padding(ThicknessHelper::FromLengths(12, 6, 12, 6));
  button.FontSize(13);
  return button;
}

}  // namespace

void MainPage::LuaEntry::ApplyStatus(LuaTask::Status status, std::wstring const& detail) {
  if (!panel || !statusText || !detailText || !toggleButton || !task) {
    return;
  }
  const bool running = status == LuaTask::Status::Running;
  panel.Background(Brush(running ? RowRunningBg() : RowBg()));
  statusText.Text(winrt::hstring(LuaTask::Describe(status)));
  statusText.Foreground(Brush(running ? Accent() : status == LuaTask::Status::Error ? ErrorFg() : MutedFg()));
  const std::wstring shown = detail.empty() ? task->Path() : detail;
  detailText.Text(winrt::hstring(shown));
  toggleButton.Content(box_value(winrt::hstring(running ? L"Stop" : L"Start")));
}

MainPage::MainPage() {
  if (auto window = CoreWindow::GetForCurrentThread()) {
    uiDispatcher_ = window.Dispatcher();
  }
  BuildUi();
  ApplySystemChrome();
  log::Write(L"main: ready");
}

void MainPage::BuildUi() {
  root_ = Grid();
  root_.Background(Brush(Bg()));

  auto headerRow = RowDefinition();
  headerRow.Height(GridLengthHelper::Auto());
  auto listRow = RowDefinition();
  listRow.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
  auto statusRow = RowDefinition();
  statusRow.Height(GridLengthHelper::Auto());
  root_.RowDefinitions().Append(headerRow);
  root_.RowDefinitions().Append(listRow);
  root_.RowDefinitions().Append(statusRow);

  auto header = Grid();
  header.Background(Brush(HeaderBg()));
  header.Padding(ThicknessHelper::FromLengths(12, 8, 12, 8));
  auto titleColumn = ColumnDefinition();
  titleColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
  auto addColumn = ColumnDefinition();
  addColumn.Width(GridLengthHelper::Auto());
  header.ColumnDefinitions().Append(titleColumn);
  header.ColumnDefinitions().Append(addColumn);

  auto title = TextBlock();
  title.Text(L"LuaManager");
  title.FontSize(22);
  title.Foreground(Brush(Fg()));
  title.VerticalAlignment(VerticalAlignment::Center);
  Grid::SetColumn(title, 0);
  header.Children().Append(title);

  addButton_ = MakeButton(winrt::hstring(L"+"));
  addButton_.FontSize(20);
  addButton_.MinWidth(44);
  addButton_.MinHeight(40);
  Grid::SetColumn(addButton_, 1);
  header.Children().Append(addButton_);
  Grid::SetRow(header, 0);
  root_.Children().Append(header);

  listScroll_ = ScrollViewer();
  listScroll_.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
  listScroll_.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
  entriesPanel_ = StackPanel();
  entriesPanel_.Margin(ThicknessHelper::FromLengths(12, 8, 12, 8));
  listScroll_.Content(entriesPanel_);
  Grid::SetRow(listScroll_, 1);
  root_.Children().Append(listScroll_);

  emptyText_ = TextBlock();
  emptyText_.Text(L"No Lua scripts yet. Tap + to add one.");
  emptyText_.FontSize(14);
  emptyText_.Foreground(Brush(MutedFg()));
  emptyText_.TextWrapping(TextWrapping::Wrap);
  emptyText_.HorizontalAlignment(HorizontalAlignment::Center);
  emptyText_.VerticalAlignment(VerticalAlignment::Center);
  emptyText_.Margin(ThicknessHelper::FromLengths(24, 0, 24, 0));
  Grid::SetRow(emptyText_, 1);
  root_.Children().Append(emptyText_);

  statusText_ = TextBlock();
  statusText_.FontSize(11);
  statusText_.Foreground(Brush(MutedFg()));
  statusText_.TextTrimming(TextTrimming::CharacterEllipsis);
  statusText_.Margin(ThicknessHelper::FromLengths(12, 4, 12, 8));
  Grid::SetRow(statusText_, 2);
  root_.Children().Append(statusText_);

  RefreshEmptyState();
}

void MainPage::WireEvents() {
  std::weak_ptr<MainPage> weakPage = weak_from_this();
  addButton_.Click([weakPage](IInspectable const&, RoutedEventArgs const&) {
    if (auto page = weakPage.lock()) {
      page->AddLua();
    }
  });
}

void MainPage::ApplySystemChrome() {
  try {
    auto view = ApplicationView::GetForCurrentView();
    view.SetDesiredBoundsMode(ApplicationViewBoundsMode::UseVisible);
    view.VisibleBoundsChanged([this](IInspectable const&, IInspectable const&) {
      ApplyVisibleBounds();
    });
    ApplyVisibleBounds();
  } catch (...) {
  }

  try {
    if (ApiInformation::IsTypePresent(L"Windows.UI.ViewManagement.StatusBar")) {
      auto bar = StatusBar::GetForCurrentView();
      bar.BackgroundColor(Bg());
      bar.BackgroundOpacity(1.0);
      bar.ForegroundColor(Fg());
    }
  } catch (...) {
  }
}

void MainPage::ApplyVisibleBounds() {
  try {
    auto view = ApplicationView::GetForCurrentView();
    const Rect visible = view.VisibleBounds();
    const Rect window = Window::Current().Bounds();
    auto sane = [](double value) { return (value > 0 && value < 400) ? value : 0.0; };
    const double left = visible.X - window.X;
    const double top = visible.Y - window.Y;
    const double right = (window.X + window.Width) - (visible.X + visible.Width);
    const double bottom = (window.Y + window.Height) - (visible.Y + visible.Height);
    root_.Padding(ThicknessHelper::FromLengths(sane(left), sane(top), sane(right), sane(bottom)));
  } catch (...) {
  }
}

void MainPage::ShowStatus(hstring const& text) {
  if (statusText_) {
    statusText_.Text(text);
  }
}

void MainPage::AddLua() {
  log::Write(L"main: add clicked");
  AddLuaAsync();
}

winrt::fire_and_forget MainPage::AddLuaAsync() {
  using namespace winrt::Windows::Storage;
  using namespace winrt::Windows::Storage::Pickers;

  try {
    FileOpenPicker picker;
    picker.SuggestedStartLocation(PickerLocationId::Downloads);
    picker.FileTypeFilter().Append(L".lua");

    const StorageFile file = co_await picker.PickSingleFileAsync();
    if (!file) {
      co_return;
    }
    ShowStatus(winrt::hstring(L"Loading " + std::wstring(file.Name()) + L"\u2026"));

    const auto text = co_await FileIO::ReadTextAsync(file);
    const std::string source = winrt::to_string(std::wstring_view(text.c_str(), text.size()));
    std::wstring path;
    try {
      path = std::wstring(file.Path());
    } catch (...) {
      path = std::wstring(file.Name());
    }

    auto task = std::make_shared<LuaTask>(std::wstring(file.Name()), path, source);
    auto entry = AddEntry(task);
    std::weak_ptr<MainPage> weakPage = weak_from_this();
    std::weak_ptr<LuaEntry> weakEntry = entry;
    task->SetStatusHandler([weakPage, weakEntry](LuaTask::Status status, std::wstring detail) {
      auto page = weakPage.lock();
      auto target = weakEntry.lock();
      if (!page || !target || !page->uiDispatcher_) {
        return;
      }
      page->uiDispatcher_.RunAsync(CoreDispatcherPriority::Normal, [target, status, detail]() {
        if (!target->removed) {
          target->ApplyStatus(status, detail);
        }
      });
    });
    task->Start();
    ShowStatus(winrt::hstring(L"Started " + std::wstring(file.Name())));
  } catch (winrt::hresult_error const& error) {
    log::Write(L"main: add failed " + std::wstring(error.message()));
    ShowStatus(L"Could not add Lua script");
  } catch (...) {
    log::Write(L"main: add failed");
    ShowStatus(L"Could not add Lua script");
  }
}

std::shared_ptr<MainPage::LuaEntry> MainPage::AddEntry(std::shared_ptr<LuaTask> const& task) {
  auto entry = std::make_shared<LuaEntry>(task);
  auto row = Grid();
  row.Margin(ThicknessHelper::FromLengths(0, 0, 0, 6));
  row.Padding(ThicknessHelper::FromLengths(8, 8, 8, 8));
  row.Background(Brush(RowBg()));

  auto infoColumn = ColumnDefinition();
  infoColumn.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
  auto statusColumn = ColumnDefinition();
  statusColumn.Width(GridLengthHelper::Auto());
  auto actionsColumn = ColumnDefinition();
  actionsColumn.Width(GridLengthHelper::Auto());
  row.ColumnDefinitions().Append(infoColumn);
  row.ColumnDefinitions().Append(statusColumn);
  row.ColumnDefinitions().Append(actionsColumn);

  auto info = StackPanel();
  entry->nameText = TextBlock();
  entry->nameText.Text(winrt::hstring(task->Name()));
  entry->nameText.FontSize(14);
  entry->nameText.Foreground(Brush(Fg()));
  entry->nameText.TextTrimming(TextTrimming::CharacterEllipsis);
  info.Children().Append(entry->nameText);

  entry->detailText = TextBlock();
  const std::wstring initialDetail = task->Path().empty() ? task->Name() : task->Path();
  entry->detailText.Text(winrt::hstring(initialDetail));
  entry->detailText.FontSize(11);
  entry->detailText.Foreground(Brush(MutedFg()));
  entry->detailText.TextTrimming(TextTrimming::CharacterEllipsis);
  info.Children().Append(entry->detailText);
  Grid::SetColumn(info, 0);
  row.Children().Append(info);

  entry->statusText = TextBlock();
  entry->statusText.FontSize(12);
  entry->statusText.VerticalAlignment(VerticalAlignment::Center);
  entry->statusText.Margin(ThicknessHelper::FromLengths(8, 0, 8, 0));
  Grid::SetColumn(entry->statusText, 1);
  row.Children().Append(entry->statusText);

  auto actions = StackPanel();
  actions.Orientation(Orientation::Horizontal);
  actions.VerticalAlignment(VerticalAlignment::Center);

  entry->toggleButton = MakeButton(winrt::hstring(L"Start"));
  entry->toggleButton.Margin(ThicknessHelper::FromLengths(0, 0, 6, 0));
  actions.Children().Append(entry->toggleButton);

  entry->removeButton = MakeButton(winrt::hstring(L"Remove"));
  actions.Children().Append(entry->removeButton);
  Grid::SetColumn(actions, 2);
  row.Children().Append(actions);

  entry->panel = row;
  std::weak_ptr<MainPage> weakPage = weak_from_this();
  std::weak_ptr<LuaEntry> weakEntry = entry;
  entry->toggleButton.Click([weakPage, weakEntry](IInspectable const&, RoutedEventArgs const&) {
    auto page = weakPage.lock();
    auto target = weakEntry.lock();
    if (page && target) {
      page->ToggleEntry(target);
    }
  });
  entry->removeButton.Click([weakPage, weakEntry](IInspectable const&, RoutedEventArgs const&) {
    auto page = weakPage.lock();
    auto target = weakEntry.lock();
    if (page && target) {
      page->RemoveEntry(target);
    }
  });

  entriesPanel_.Children().Append(row);
  entries_.push_back(entry);
  entry->ApplyStatus(task->GetStatus(), {});
  RefreshEmptyState();
  return entry;
}

void MainPage::ToggleEntry(std::shared_ptr<LuaEntry> const& entry) {
  if (!entry || !entry->task) {
    return;
  }
  if (entry->task->GetStatus() == LuaTask::Status::Running) {
    entry->task->Stop();
    ShowStatus(winrt::hstring(L"Stopped " + std::wstring(entry->task->Name())));
  } else {
    entry->task->Start();
    ShowStatus(winrt::hstring(L"Started " + std::wstring(entry->task->Name())));
  }
}

void MainPage::RemoveEntry(std::shared_ptr<LuaEntry> const& entry) {
  if (!entry || !entry->task) {
    return;
  }
  entry->removed = true;
  entry->task->Stop();
  uint32_t index = 0;
  if (entriesPanel_.Children().IndexOf(entry->panel, index)) {
    entriesPanel_.Children().RemoveAt(index);
  }
  entries_.erase(std::remove(entries_.begin(), entries_.end(), entry), entries_.end());
  RefreshEmptyState();
  ShowStatus(winrt::hstring(L"Removed " + std::wstring(entry->task->Name())));
}

void MainPage::StopAll() {
  for (auto const& entry : entries_) {
    if (entry && entry->task) {
      entry->task->Stop();
    }
  }
}

void MainPage::RefreshEmptyState() {
  if (!emptyText_) {
    return;
  }
  emptyText_.Visibility(entries_.empty() ? Visibility::Visible : Visibility::Collapsed);
}

}  // namespace luamanager
