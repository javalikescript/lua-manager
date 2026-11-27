#include "pch.h"

#include <string_view>

#include "Log.h"
#include "Lua.h"
#include "LuaTask.h"

namespace luamanager {
namespace {

constexpr char kTaskRegistryKey[] = "LuaManager.Task";
constexpr int kHookInstructionCount = 1000;

std::wstring FromUtf8(std::string const& value) {
  return std::wstring(winrt::to_hstring(std::string_view(value)).c_str());
}

}  // namespace

LuaTask::LuaTask(std::wstring name, std::wstring path, std::string source)
    : name_(name), path_(path), source_(source) {
  chunkName_ = "=" + winrt::to_string(std::wstring_view(name_));
}

LuaTask::~LuaTask() {
  Stop();
}

void LuaTask::Start() {
  std::lock_guard<std::mutex> lock(threadMutex_);
  if (GetStatus() == Status::Running) {
    return;
  }
  if (thread_.joinable()) {
    thread_.join();
  }
  stop_.store(false, std::memory_order_relaxed);
  SetStatus(Status::Running, L"");
  thread_ = std::thread([this]() { Run(); });
}

void LuaTask::Stop() {
  stop_.store(true, std::memory_order_relaxed);
  waitCv_.notify_all();

  std::lock_guard<std::mutex> lock(threadMutex_);
  if (thread_.joinable()) {
    thread_.join();
  }
  if (GetStatus() == Status::Running) {
    SetStatus(Status::Stopped, L"Stopped");
  }
}

LuaTask::Status LuaTask::GetStatus() const {
  return status_.load(std::memory_order_relaxed);
}

void LuaTask::SetStatusHandler(StatusHandler handler) {
  std::lock_guard<std::mutex> lock(stateMutex_);
  handler_ = handler;
}

std::wstring LuaTask::Describe(Status status) {
  switch (status) {
    case Status::Running:
      return L"Running";
    case Status::Stopped:
      return L"Stopped";
    case Status::Finished:
      return L"Finished";
    case Status::Error:
      return L"Error";
  }
  return L"Stopped";
}

void LuaTask::Wait(int milliseconds) {
  std::unique_lock<std::mutex> lock(waitMutex_);
  waitCv_.wait_for(lock, std::chrono::milliseconds(milliseconds), [this]() {
    return stop_.load(std::memory_order_relaxed);
  });
}

void LuaTask::SetStatus(Status status, std::wstring detail) {
  StatusHandler handler;
  std::wstring value;
  {
    std::lock_guard<std::mutex> lock(stateMutex_);
    status_.store(status, std::memory_order_relaxed);
    detail_ = detail;
    value = detail_;
    handler = handler_;
  }
  if (handler) {
    handler(status, value);
  }
}

LuaTask* LuaTask::FromState(lua_State* state) {
  lua_getfield(state, LUA_REGISTRYINDEX, kTaskRegistryKey);
  auto* task = static_cast<LuaTask*>(lua_touserdata(state, -1));
  lua_pop(state, 1);
  return task;
}

void __cdecl LuaTask::StopHook(lua_State* state, struct lua_Debug*) {
  LuaTask* task = FromState(state);
  if (task && task->stop_.load(std::memory_order_relaxed)) {
    luaL_error(state, "execution stopped");
  }
}

int __cdecl LuaTask::Sleep(lua_State* state) {
  LuaTask* task = FromState(state);
  int milliseconds = static_cast<int>(luaL_checkinteger(state, 1));
  if (milliseconds < 0) {
    milliseconds = 0;
  }
  if (task) {
    task->Wait(milliseconds);
  }
  return 0;
}

int __cdecl LuaTask::Print(lua_State* state) {
  std::wstring line;
  const int count = lua_gettop(state);
  for (int index = 1; index <= count; ++index) {
    size_t length = 0;
    const char* text = luaL_tolstring(state, index, &length);
    if (text && length) {
      line += FromUtf8(std::string(text, length));
    }
    if (index < count) {
      line += L" ";
    }
    lua_pop(state, 1);
  }
  log::Write(L"lua: " + line);
  return 0;
}

void LuaTask::Run() {
  log::Write(L"lua: starting " + name_);
  lua_State* state = luaL_newstate();
  if (!state) {
    SetStatus(Status::Error, L"Could not create Lua state");
    return;
  }

  luaL_openlibs(state);
  lua_pushcfunction(state, &LuaTask::Sleep);
  lua_setglobal(state, "sleep");
  lua_pushcfunction(state, &LuaTask::Print);
  lua_setglobal(state, "print");

  lua_getglobal(state, "os");
  if (lua_istable(state, -1)) {
    lua_pushliteral(state, "execute");
    lua_pushnil(state);
    lua_settable(state, -3);
  }
  lua_pop(state, 1);

  lua_pushlightuserdata(state, this);
  lua_setfield(state, LUA_REGISTRYINDEX, kTaskRegistryKey);
  lua_sethook(state, &LuaTask::StopHook, LUA_MASKCOUNT, kHookInstructionCount);

  int status = luaL_loadbuffer(state, source_.data(), source_.size(), chunkName_.c_str());
  if (status == LUA_OK) {
    status = lua_pcall(state, 0, 0, 0);
  }

  Status finalStatus = Status::Finished;
  std::wstring detail;
  if (status != LUA_OK) {
    const char* message = lua_tostring(state, -1);
    detail = message ? FromUtf8(message) : L"Unknown Lua error";
    finalStatus = stop_.load(std::memory_order_relaxed) ? Status::Stopped : Status::Error;
  }

  lua_sethook(state, nullptr, 0, 0);
  lua_close(state);
  SetStatus(finalStatus, detail);
  log::Write(L"lua: " + name_ + L" " + Describe(finalStatus));
}

}  // namespace luamanager
