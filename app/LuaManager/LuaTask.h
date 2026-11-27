#pragma once

#include <string>

struct lua_State;
struct lua_Debug;

namespace luamanager {

class LuaTask {
 public:
  enum class Status { Running, Stopped, Finished, Error };
  using StatusHandler = std::function<void(Status, std::wstring)>;

  LuaTask(std::wstring name, std::wstring path, std::string source);
  ~LuaTask();

  void Start();
  void Stop();
  Status GetStatus() const;
  std::wstring const& Name() const { return name_; }
  std::wstring const& Path() const { return path_; }
  void SetStatusHandler(StatusHandler handler);
  static std::wstring Describe(Status status);

 private:
  void Run();
  void Wait(int milliseconds);
  void SetStatus(Status status, std::wstring detail);
  static LuaTask* FromState(lua_State* state);
  static void __cdecl StopHook(lua_State* state, struct lua_Debug* ar);
  static int __cdecl Sleep(lua_State* state);
  static int __cdecl Print(lua_State* state);

  std::wstring name_;
  std::wstring path_;
  std::string source_;
  std::string chunkName_;
  std::atomic<Status> status_{Status::Stopped};
  std::atomic<bool> stop_{false};
  std::mutex threadMutex_;
  std::mutex stateMutex_;
  std::mutex waitMutex_;
  std::condition_variable waitCv_;
  std::thread thread_;
  StatusHandler handler_;
  std::wstring detail_;
};

}  // namespace luamanager
