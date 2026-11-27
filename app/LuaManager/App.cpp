#include "pch.h"

#include "Log.h"
#include "MainPage.h"

using namespace winrt;
using namespace winrt::Windows::ApplicationModel;
using namespace winrt::Windows::ApplicationModel::Activation;
using namespace winrt::Windows::Storage;
using namespace winrt::Windows::UI::Xaml;
using namespace winrt::Windows::UI::Xaml::Markup;

namespace luamanager {

struct App : ApplicationT<App, IXamlMetadataProvider> {
  std::shared_ptr<MainPage> page_;

  App() {
    try {
      log::Init(std::wstring(ApplicationData::Current().LocalFolder().Path()));
      log::Write(L"app: starting");
    } catch (...) {
    }

    try {
      UnhandledException([](IInspectable const&, UnhandledExceptionEventArgs const& args) {
        log::Write(L"FATAL: " + std::wstring(args.Message()));
      });
    } catch (...) {
    }

    try {
      Suspending([this](IInspectable const&, SuspendingEventArgs const& args) {
        log::Write(L"app: suspending");
        if (page_) {
          page_->StopAll();
        }
        auto deferral = args.SuspendingOperation().GetDeferral();
        deferral.Complete();
      });
    } catch (...) {
    }

    try {
      Resuming([](IInspectable const&, IInspectable const&) {
        log::Write(L"app: resuming");
      });
    } catch (...) {
    }
  }

  void OnLaunched(LaunchActivatedEventArgs const&) {
    EnsureContent();
    Window::Current().Activate();
    log::Write(L"app: launched");
  }

  void EnsureContent() {
    if (!page_) {
      page_ = std::make_shared<MainPage>();
      page_->WireEvents();
    }
    if (!Window::Current().Content()) {
      Window::Current().Content(page_->Root());
    }
  }

  IXamlType GetXamlType(winrt::Windows::UI::Xaml::Interop::TypeName const&) {
    return nullptr;
  }

  IXamlType GetXamlType(hstring const&) {
    return nullptr;
  }

  com_array<XmlnsDefinition> GetXmlnsDefinitions() {
    return {};
  }
};

}  // namespace luamanager

int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  winrt::init_apartment(winrt::apartment_type::multi_threaded);
  Application::Start([](auto&&) { winrt::make<luamanager::App>(); });
  return 0;
}
