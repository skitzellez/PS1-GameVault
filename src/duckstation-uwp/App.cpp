#define NOMINMAX

#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.ViewManagement.Core.h>
#include <winrt/Windows.Graphics.Display.Core.h>
#include <winrt/Windows.Gaming.Input.h>
#include <winrt/Windows.System.h>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_stdlib.h"

#include "core/achievements.h"
#include "core/fullscreen_ui.h"
#include "core/game_list.h"
#include "core/host.h"
#include "core/settings.h"
#include "core/system.h"
#include "common/crash_handler.h"
#include "common/error.h"
#include "common/file_system.h"
#include "common/log.h"
#include "common/path.h"
#include "common/threading.h"
#include "util/imgui_manager.h"
#include "util/ini_settings_interface.h"
#include "util/input_manager.h"
#include "util/input_source.h"
#include "util/xinput_source.h"
#include "util/platform_misc.h"
#include "IconsFontAwesome5.h"
#include "IconsPromptFont.h"
#include "UWPUtils.h"

#include <thread>
#include <chrono>

#include "win32_key_names.h"


#include "util/imgui_fullscreen.h"
#include "util/gpu_device.h"
#include "core/bus.h"
#include <gamingdeviceinformation.h>
#include "common/progress_callback.h"
#include "common/small_string.h"
#include "common/string_util.h"

#include <condition_variable>
#include <deque>
#include <iomanip>
#include <mutex>
#include <sstream>

Log_SetChannel(App);

using namespace winrt;

using namespace winrt::Windows;
using namespace winrt::Windows::ApplicationModel::Core;
using namespace winrt::Windows::Graphics::Display::Core;
using namespace winrt::Windows::Foundation::Numerics;
using namespace winrt::Windows::UI;
using namespace winrt::Windows::UI::Core;
using namespace winrt::Windows::UI::Composition;

static constexpr u32 SETTINGS_VERSION = 3;
static constexpr auto CPU_THREAD_POLL_INTERVAL = std::chrono::milliseconds(8); // how often we'll poll controllers when paused


namespace WinRTHost {
// this sucks. a necessary evil, i suppose...
// why couldn't they have just stuck with fullscreen.h?
class AsyncOpProgressCallback final : public ProgressCallback
{
public:
  AsyncOpProgressCallback(std::string name);
  ~AsyncOpProgressCallback() override;

  ALWAYS_INLINE const std::string& GetName() const { return m_name; }

  void PushState() override;
  void PopState() override;

  void SetCancellable(bool cancellable) override;
  void SetTitle(const std::string_view title) override;
  void SetStatusText(const std::string_view text) override;
  void SetProgressRange(u32 range) override;
  void SetProgressValue(u32 value) override;

  void DisplayError(const std::string_view message) override;
  void DisplayWarning(const std::string_view message) override;
  void DisplayInformation(const std::string_view message) override;
  void DisplayDebugMessage(const std::string_view message) override;

  void ModalError(const std::string_view message) override;
  bool ModalConfirmation(const std::string_view message) override;
  void ModalInformation(const std::string_view message) override;

  void SetCancelled();

private:
  void Redraw(bool force);

  std::string m_name;
  int m_last_progress_percent = -1;
};

  static bool InitializeConfig();
  static bool InBatchMode();
  static std::optional<WindowInfo> GetPlatformWindowInfo();

  static std::string GetResourcePath(std::string_view name, bool allow_override);

  static void StartCPUThread();
  static void StopCPUThread();
  static void ProcessPlatformWindowResize(s32 width, s32 height, float scale);
  static void CPUThreadEntryPoint();
  static void CPUThreadMainLoop();
  static void StartAsyncOp(std::function<void(ProgressCallback*)> callback);
  static void CancelAsyncOp();
  static void AsyncOpThreadEntryPoint(std::function<void(ProgressCallback*)> callback);
  static void ProcessCPUThreadEvents(bool block);
  static void SaveSettings(); 
  static void SetXboxSettings(INISettingsInterface& si);
  static void UseGameVaultHome(const std::string& home);

  //////////////////////////////////////////////////////////////////////////
  // Local variable declarations
  //////////////////////////////////////////////////////////////////////////
  static winrt::Windows::UI::Core::CoreWindow* s_corewind = NULL;

  static std::unique_ptr<INISettingsInterface> s_base_settings_interface;
  static bool s_batch_mode = false;
  static bool s_is_fullscreen = false;
  static bool s_was_paused_by_focus_loss = false;

  static Threading::Thread s_cpu_thread;
  static Threading::KernelSemaphore s_platform_window_updated;
  static std::atomic_bool s_running{false};
  static std::mutex s_cpu_thread_events_mutex;
  static std::condition_variable s_cpu_thread_event_done;
  static std::condition_variable s_cpu_thread_event_posted;
  static std::deque<std::pair<std::function<void()>, bool>> s_cpu_thread_events;
  static u32 s_blocking_cpu_events_pending = 0; // TODO: Token system would work better here.

  static std::mutex s_async_op_mutex;
  static std::thread s_async_op_thread;
  static std::string s_uwpPath;
  static AsyncOpProgressCallback* s_async_op_progress = nullptr;

  static bool is_running_on_xbox;

  // GV: set when a launcher (Game Vault) started a game with launchOnExit=: closing that game returns to it.
  static std::atomic_bool s_exit_when_game_closes{false};

  // GV: set by Return to Game Vault / View + Menu held: open Game Vault when the app leaves.
  static std::atomic_bool s_return_to_vault{false};

  // GV test hook: "keeplog" in gv_boot.txt keeps the log in LocalState (readable through Device Portal).
  static bool s_keep_local_log = false;
  } // namespace WinRTHost

// if the program is running on an Xbox console, set Xbox specific options
void WinRTHost::SetXboxSettings(INISettingsInterface& si)
{
  si.SetStringValue("Main", "ControllerBackend", "XInput");

  // Set up an analog controller in port 1.
  si.SetStringValue("Pad1", "Type",       "AnalogController");
  si.SetStringValue("Pad1", "Up",         "XInput-0/DPadUp");
  si.SetStringValue("Pad1", "Down",       "XInput-0/DPadDown");
  si.SetStringValue("Pad1", "Left",       "XInput-0/DPadLeft");
  si.SetStringValue("Pad1", "Right",      "XInput-0/DPadRight");
  si.SetStringValue("Pad1", "Select", "XInput-0/Back");
  si.SetStringValue("Pad1", "Start",      "XInput-0/Start");
  si.SetStringValue("Pad1", "Triangle",   "XInput-0/Y");
  si.SetStringValue("Pad1", "Cross",      "XInput-0/A");
  si.SetStringValue("Pad1", "Circle",     "XInput-0/B");
  si.SetStringValue("Pad1", "Square",     "XInput-0/X");
  si.SetStringValue("Pad1", "L1",         "XInput-0/LeftShoulder");
  si.SetStringValue("Pad1", "L2",         "XInput-0/+LeftTrigger");
  si.SetStringValue("Pad1", "R1",         "XInput-0/RightShoulder");
  si.SetStringValue("Pad1", "R2",         "XInput-0/+RightTrigger");
  si.SetStringValue("Pad1", "L3",         "XInput-0/LeftStick");
  si.SetStringValue("Pad1", "R3",         "XInput-0/RightStick");
  si.SetStringValue("Pad1", "LLeft",      "XInput-0/-LeftX");
  si.SetStringValue("Pad1", "LRight",     "XInput-0/+LeftX");
  si.SetStringValue("Pad1", "LDown",      "XInput-0/+LeftY");
  si.SetStringValue("Pad1", "LUp",        "XInput-0/-LeftY");
  si.SetStringValue("Pad1", "RLeft",      "XInput-0/-RightX");
  si.SetStringValue("Pad1", "RRight",     "XInput-0/+RightX");
  si.SetStringValue("Pad1", "RDown",      "XInput-0/+RightY");
  si.SetStringValue("Pad1", "RUp",        "XInput-0/-RightY");
  si.SetStringValue("Pad1", "SmallMotor", "XInput-0/SmallMotor");
  si.SetStringValue("Pad1", "LargeMotor", "XInput-0/LargeMotor");

  // we have chords!
  // GV: View + Menu opens the menu like every Game Vault emulator (hold it 1.5 s = back to Game Vault, see
  // xinput_source.cpp); L3 + R3 still works.
  si.SetStringList("Hotkeys", "OpenPauseMenu",
                   {"XInput-0/Back & XInput-0/Start", "XInput-0/LeftStick & XInput-0/RightStick"});

  si.SetStringValue("CPU", "FastmemMode", "LUT");

  si.SetBoolValue("Display", "DisplayAllFrames", true);
  si.SetBoolValue("Main", "SyncToHostRefreshRate", true);
  si.SetStringValue("Display", "SyncMode", "VSync");

  if (is_running_on_xbox)
  {
    si.SetStringValue("GPU", "Renderer", "D3D12");
    si.SetFloatValue("Display", "MaxFPS", 60.0f);
  }
}

bool WinRTHost::InitializeConfig()
{
  // TODO: Might need thise
  std::string settings_filename = Path::Combine(EmuFolders::DataRoot, "settings.ini");

  INFO_LOG("Loading config from {}.", settings_filename);
  s_base_settings_interface = std::make_unique<INISettingsInterface>(std::move(settings_filename));
  Host::Internal::SetBaseSettingsLayer(s_base_settings_interface.get());

  u32 settings_version;
  if (!s_base_settings_interface->Load() ||
      !s_base_settings_interface->GetUIntValue("Main", "SettingsVersion", &settings_version) ||
      settings_version != SETTINGS_VERSION)
  {
    if (s_base_settings_interface->ContainsValue("Main", "SettingsVersion"))
    {
      // NOTE: No point translating this, because there's no config loaded, so no language loaded.
      Host::ReportErrorAsync("Error", fmt::format("Settings version {} does not match expected version {}, resetting.",
                                                  settings_version, SETTINGS_VERSION));
    }

    s_base_settings_interface->SetUIntValue("Main", "SettingsVersion", SETTINGS_VERSION);

    ::System::SetDefaultSettings(*s_base_settings_interface);
    EmuFolders::SetDefaults();
    EmuFolders::Save(*s_base_settings_interface);

	InputManager::SetDefaultSourceConfig(*s_base_settings_interface);
    Settings::SetDefaultControllerConfig(*s_base_settings_interface);
    Settings::SetDefaultHotkeyConfig(*s_base_settings_interface);

    // set up xbox settings after we have done all this stuff
    // otherwise, keyboard will override the Xbox controller, which sucks!
    SetXboxSettings(*s_base_settings_interface);
  }
    
  // GV: settings made by builds before View + Menu: add it once.
  if (!s_base_settings_interface->GetBoolValue("GameVault", "ViewMenuPause", false))
  {
    s_base_settings_interface->SetStringList(
      "Hotkeys", "OpenPauseMenu", {"XInput-0/Back & XInput-0/Start", "XInput-0/LeftStick & XInput-0/RightStick"});
    s_base_settings_interface->SetBoolValue("GameVault", "ViewMenuPause", true);
  }

  s_base_settings_interface->Save();

  EmuFolders::LoadConfig(*s_base_settings_interface.get());
  EmuFolders::EnsureFoldersExist();

  // GV: free PS1 BIOS so games start with no BIOS hunting. A real BIOS in the same folder always wins
  // (the engine ranks OpenBIOS last).
  {
    const std::string openbios_dst = Path::Combine(EmuFolders::Bios, "openbios.bin");
    const std::string openbios_src = Path::Combine(EmuFolders::Resources, "openbios.bin");
    if (!FileSystem::FileExists(openbios_dst.c_str()) && FileSystem::FileExists(openbios_src.c_str()))
    {
      if (!FileSystem::CopyFilePath(openbios_src.c_str(), openbios_dst.c_str(), false))
        WARNING_LOG("Could not copy OpenBIOS to {}", openbios_dst);
    }
  }


  return true;
}

bool WinRTHost::InBatchMode()
{
    return s_batch_mode;
}

std::optional<WindowInfo> WinRTHost::GetPlatformWindowInfo()
{
    WindowInfo wi;

    if (s_corewind)
    {
      // changing these is a quest of futility, take it from me
      // UWP corewind Bounds are always 1080p. no matter what.
      // it's strange and fucked up and accessing the Bounds
      // sometimes decides it just Feels like crashing. don't trust the corewind.
      u32 width = 1920, height = 1080;
      float scale = 1.0;
      if (is_running_on_xbox)
      {
        HdmiDisplayInformation hdi = HdmiDisplayInformation::GetForCurrentView();
        if (hdi)
        {
          width = hdi.GetCurrentDisplayMode().ResolutionWidthInRawPixels();
          height = hdi.GetCurrentDisplayMode().ResolutionHeightInRawPixels();
          // Our UI is based on 1080p, and we're adding a modifier to zoom in by 80%
          scale = ((float)width / 1920.0f) * 1.8f;
        }
      }

      wi.surface_width = width;
      wi.surface_height = height;
      wi.surface_scale = 1.0f;
      wi.type = WindowInfo::Type::WINRT;
      wi.window_handle = reinterpret_cast<void*>(winrt::get_abi(*s_corewind));
    }
    else
    {
      wi.type = WindowInfo::Type::Surfaceless;
    }

    return wi;
}

void WinRTHost::SaveSettings()
{
    auto lock = Host::GetSettingsLock();
    if (!s_base_settings_interface->Save())
      ERROR_LOG("Failed to save settings.");
}

void WinRTHost::StartCPUThread()
{
    s_running.store(true, std::memory_order_release);
    s_cpu_thread.Start(CPUThreadEntryPoint);
}

void WinRTHost::StopCPUThread()
{
    if (!s_cpu_thread.Joinable()) { return; }

    {
      std::unique_lock lock(s_cpu_thread_events_mutex);
      s_running.store(false, std::memory_order_release);
      s_cpu_thread_event_posted.notify_one();
    }
    s_cpu_thread.Join();
}

void WinRTHost::ProcessPlatformWindowResize(s32 width, s32 height, float scale)
{
  Host::RunOnCPUThread([width, height, scale]() {
    if (!g_gpu_device)
      return;
    g_gpu_device->ResizeWindow(width, height, scale);
    ImGuiManager::WindowResized(static_cast<float>(g_gpu_device->GetWindowWidth()),
                                static_cast<float>(g_gpu_device->GetWindowHeight()));
    ::System::HostDisplayResized();
  });
}


void WinRTHost::CPUThreadEntryPoint()
{
    Threading::SetNameOfCurrentThread("CPU Thread");

    // input source setup must happen on emu thread
    Error startup_error;
    // GV: CPUThreadInitialize loads the settings and creates the input sources (pads). Without it the
    // menu has no controller until a game boots.
    if (!::System::Internal::ProcessStartup(&startup_error) ||
        !::System::Internal::CPUThreadInitialize(&startup_error))
    {
      ERROR_LOG("ProcessStartup() failed: {}", startup_error.GetDescription());
      s_running.store(false, std::memory_order_release);
      return;
    }

    // start the fullscreen UI and get it going
    Error gpu_error;
    if (Host::CreateGPUDevice(Settings::GetRenderAPIForRenderer(g_settings.gpu_renderer), &gpu_error) &&
        FullscreenUI::Initialize())
    {
      // kick a game list refresh if we're not in batch mode
      if (!InBatchMode())
        Host::RefreshGameListAsync(false);

      WinRTHost::CPUThreadMainLoop();

      Host::CancelGameListRefresh();
    }

    // finish any events off (e.g. shutdown system with save)
    ProcessCPUThreadEvents(false);

    if (::System::IsValid())
      ::System::ShutdownSystem(false);
    Host::ReleaseGPUDevice();
    Host::ReleaseRenderWindow();

    ::System::Internal::CPUThreadShutdown();
    ::System::Internal::ProcessShutdown();
}

void WinRTHost::CPUThreadMainLoop()
{
    while (s_running.load(std::memory_order_acquire))
    {
      if (::System::IsRunning())
      {
          ::System::Execute();
          continue;
      }

      Host::PumpMessagesOnCPUThread();
      ::System::Internal::IdlePollUpdate();
      if (g_gpu_device)
      {
        ::System::PresentDisplay(false, false);
        if (!g_gpu_device->IsVSyncModeBlocking())
          g_gpu_device->ThrottlePresentation();
      }
    }
}

void WinRTHost::ProcessCPUThreadEvents(bool block)
{
    std::unique_lock lock(s_cpu_thread_events_mutex);

    for (;;)
    {
      if (s_cpu_thread_events.empty())
      {
        if (!block || !s_running.load(std::memory_order_acquire))
          return;

        // we still need to keep polling the controllers when we're paused
        do
        {
          InputManager::PollSources();
        } while (!s_cpu_thread_event_posted.wait_for(lock, CPU_THREAD_POLL_INTERVAL,
                                                     []() { return !s_cpu_thread_events.empty(); }));
      }

      // return after processing all events if we had one
      block = false;

      auto event = std::move(s_cpu_thread_events.front());
      s_cpu_thread_events.pop_front();
      lock.unlock();
      event.first();
      lock.lock();

      if (event.second)
      {
        s_blocking_cpu_events_pending--;
        s_cpu_thread_event_done.notify_one();
      }
    }
}

void WinRTHost::StartAsyncOp(std::function<void(ProgressCallback*)> callback)
{
    CancelAsyncOp();
    s_async_op_thread = std::thread(AsyncOpThreadEntryPoint, std::move(callback));
}

void WinRTHost::CancelAsyncOp()
{
    std::unique_lock lock(s_async_op_mutex);
    if (!s_async_op_thread.joinable())
      return;

    if (s_async_op_progress)
      s_async_op_progress->SetCancelled();

    lock.unlock();
    s_async_op_thread.join();
}

void WinRTHost::AsyncOpThreadEntryPoint(std::function<void(ProgressCallback*)> callback)
{
    Threading::SetNameOfCurrentThread("Async Op");

    AsyncOpProgressCallback fs_callback("async_op");
    std::unique_lock lock(s_async_op_mutex);
    s_async_op_progress = &fs_callback;

    lock.unlock();
    callback(&fs_callback);
    lock.lock();

    s_async_op_progress = nullptr;
}

ALWAYS_INLINE std::string WinRTHost::GetResourcePath(std::string_view filename, bool allow_override)
{
    return allow_override ? EmuFolders::GetOverridableResourcePath(filename) :
                            Path::Combine(EmuFolders::Resources, filename);
}

void Host::RunOnCPUThread(std::function<void()> function, bool block /* = false */)
{
    std::unique_lock lock(WinRTHost::s_cpu_thread_events_mutex);
    WinRTHost::s_cpu_thread_events.emplace_back(std::move(function), block);
    WinRTHost::s_cpu_thread_event_posted.notify_one();
    if (block)
      WinRTHost::s_cpu_thread_event_done.wait(lock, []() { return WinRTHost::s_blocking_cpu_events_pending == 0; });
}


void Host::RefreshGameListAsync(bool invalidate_cache)
{
    WinRTHost::StartAsyncOp(
      [invalidate_cache](ProgressCallback* progress) { GameList::Refresh(invalidate_cache, false, progress); });
}

void Host::CancelGameListRefresh()
{
    WinRTHost::CancelAsyncOp();
}

// Host impls
void Host::ReportFatalError(std::string_view title, std::string_view message)
{
  ERROR_LOG("ReportFatalError: {}", message);
  abort();
}

void Host::ReportErrorAsync(std::string_view title, std::string_view message)
{
  if (!title.empty() && !message.empty())
  {
    ERROR_LOG("ReportErrorAsync: {}: {}", title, message);
  }
  else if (!message.empty())
  {
    ERROR_LOG("ReportErrorAsync: {}", message);
  }

  // Show it on screen too, so players can see why something failed.
  if (!message.empty())
    Host::AddIconOSDMessage("uwp_error", ICON_FA_EXCLAMATION_TRIANGLE,
                            title.empty() ? std::string(message) : fmt::format("{}: {}", title, message),
                            Host::OSD_ERROR_DURATION);
}

bool Host::ConfirmMessage(std::string_view title, std::string_view message)
{
  if (!title.empty() && !message.empty())
  {
    ERROR_LOG("ConfirmMessage: {}: {}", title, message);
  }
  else if (!message.empty())
  {
    ERROR_LOG("ConfirmMessage: {}", message);
  }

  return true;
}

void Host::ReportDebuggerMessage(std::string_view message)
{
  ERROR_LOG("ReportDebuggerMessage: {}", message);
}

std::span<const std::pair<const char*, const char*>> Host::GetAvailableLanguageList()
{
  return {};
}

bool Host::ChangeLanguage(const char* new_language)
{
  return false;
}

void Host::AddFixedInputBindings(SettingsInterface& si)
{
}

void Host::OnInputDeviceConnected(std::string_view identifier, std::string_view device_name)
{
  Host::AddIconOSDMessage(fmt::format("InputDeviceConnected-{}", identifier), ICON_FA_GAMEPAD,
                          fmt::format("Controller {0} ({1}) connected.", device_name, identifier), 10.0f);
}

void Host::OnInputDeviceDisconnected(InputBindingKey key, std::string_view identifier)
{
  Host::AddIconOSDMessage(fmt::format("InputDeviceConnected-{}", identifier), ICON_FA_GAMEPAD,
                          fmt::format("Controller {} disconnected.", identifier), 10.0f);
}

s32 Host::Internal::GetTranslatedStringImpl(std::string_view context, std::string_view msg, char* tbuf,
                                            size_t tbuf_space)
{
  if (msg.size() > tbuf_space)
    return -1;
  else if (msg.empty())
    return 0;

  std::memcpy(tbuf, msg.data(), msg.size());
  return static_cast<s32>(msg.size());
}

std::string Host::TranslatePluralToString(const char* context, const char* msg, const char* disambiguation, int count)
{
  TinyString count_str = TinyString::from_format("{}", count);

  std::string ret(msg);
  for (;;)
  {
    std::string::size_type pos = ret.find("%n");
    if (pos == std::string::npos)
      break;

    ret.replace(pos, 2, count_str.view());
  }

  return ret;
}

SmallString Host::TranslatePluralToSmallString(const char* context, const char* msg, const char* disambiguation,
                                               int count)
{
  SmallString ret(msg);
  ret.replace("%n", TinyString::from_format("{}", count));
  return ret;
}

std::optional<DynamicHeapArray<u8>> Host::ReadResourceFile(std::string_view filename, bool allow_override)
{
  const std::string path = WinRTHost::GetResourcePath(filename, allow_override);
  std::optional<DynamicHeapArray<u8>> ret(FileSystem::ReadBinaryFile(path.c_str()));
  if (!ret.has_value())
    ERROR_LOG("Failed to read resource file '{}'", filename);
  return ret;
}

bool Host::ResourceFileExists(std::string_view filename, bool allow_override)
{
  const std::string path = WinRTHost::GetResourcePath(filename, allow_override);
  return FileSystem::FileExists(path.c_str());
}

std::optional<std::string> Host::ReadResourceFileToString(std::string_view filename, bool allow_override)
{
  const std::string path = WinRTHost::GetResourcePath(filename, allow_override);
  std::optional<std::string> ret(FileSystem::ReadFileToString(path.c_str()));
  if (!ret.has_value())
    ERROR_LOG("Failed to read resource file to string '{}'", filename);
  return ret;
}

std::optional<std::time_t> Host::GetResourceFileTimestamp(std::string_view filename, bool allow_override)
{
  const std::string path = WinRTHost::GetResourcePath(filename, allow_override);
  FILESYSTEM_STAT_DATA sd;
  if (!FileSystem::StatFile(path.c_str(), &sd))
  {
    ERROR_LOG("Failed to stat resource file '{}'", filename);
    return std::nullopt;
  }

  return sd.ModificationTime;
}

std::optional<WindowInfo> Host::AcquireRenderWindow(bool recreate_window)
{
  return WinRTHost::GetPlatformWindowInfo();
}

void Host::ReleaseRenderWindow()
{
    // No-op
}

void Host::OnSystemStarting()
{
  // TODO: Revisit
  //s_was_paused_by_focus_loss = false;
}

void Host::OnSystemStarted()
{
}

void Host::OnSystemPaused()
{
}

void Host::OnSystemResumed()
{
}

// GV: View + Menu held 1.5 s (xinput_source.cpp): close the game; when Game Vault started it, the app then leaves
// and launchOnExit opens Game Vault again. Without a game, leave the app when a launcher is waiting.
void Host::GVHeldBackToVault()
{
  INFO_LOG("GV: View + Menu held, back to Game Vault");
  Host::GVReturnToVault();
}

void Host::GVReturnToVault()
{
  // Leave the app and open Game Vault: through launchOnExit when Game Vault started us, else gamevault: itself.
  INFO_LOG("GV: return to Game Vault");
  WinRTHost::s_return_to_vault.store(true, std::memory_order_release);
  Host::RunOnCPUThread([]() {
    if (::System::IsValid())
      ::System::ShutdownSystem(false);
    WinRTHost::s_running.store(false, std::memory_order_release);
  });
}

void WinRTHost::UseGameVaultHome(const std::string& home)
{
  // Memory cards and save states in <home>\saves\PS1, so they live on the drive with the games and survive
  // a reinstall; BIOS from <home>\bios (the player's own, or Game Vault's free OpenBIOS); log in <home>\logs
  // for Report Problems. Only for this run: settings.ini keeps the app's own folders.
  if (!FileSystem::DirectoryExists(home.c_str()))
  {
    WARNING_LOG("GV: home folder {} not found, keeping the app folders", home);
    return;
  }

  const std::string saves = Path::Combine(home, "saves\\PS1");
  EmuFolders::MemoryCards = Path::Combine(saves, "memcards");
  EmuFolders::SaveStates = Path::Combine(saves, "savestates");
  for (const std::string& dir : {EmuFolders::MemoryCards, EmuFolders::SaveStates})
  {
    Error derr;
    if (!FileSystem::EnsureDirectoryExists(dir.c_str(), true, &derr))
      ERROR_LOG("GV: could not make {}: {}", dir, derr.GetDescription());
  }

  const std::string bios = Path::Combine(home, "bios");
  if (FileSystem::DirectoryExists(bios.c_str()))
  {
    const std::string openbios = Path::Combine(bios, "openbios.bin");
    const std::string openbios_src = Path::Combine(EmuFolders::Resources, "openbios.bin");
    if (!FileSystem::FileExists(openbios.c_str()))
      FileSystem::CopyFilePath(openbios_src.c_str(), openbios.c_str(), false);
    EmuFolders::Bios = bios;
  }

  const std::string logs = Path::Combine(home, "logs");
  if (!s_keep_local_log && FileSystem::EnsureDirectoryExists(logs.c_str(), false))
    Log::SetFileOutputParams(true, Path::Combine(logs, "PS1 (DuckStation) - last session.txt").c_str(), true);

  INFO_LOG("GV: home {} -> memory cards {}, save states {}, BIOS {}", home, EmuFolders::MemoryCards,
           EmuFolders::SaveStates, EmuFolders::Bios);
}

void Host::OnSystemDestroyed()
{
  // GV: game closed after a launcher started it: leave the app so launchOnExit takes the player back.
  if (WinRTHost::s_exit_when_game_closes.load(std::memory_order_acquire))
    WinRTHost::s_running.store(false, std::memory_order_release);
}

void Host::OnIdleStateChanged()
{
}

void Host::FrameDone()
{
}

void Host::OnMediaCaptureStarted()
{
}

void Host::OnMediaCaptureStopped()
{
}

void Host::RequestResizeHostDisplay(s32 width, s32 height)
{

}

void Host::OpenURL(std::string_view url)
{
    // opening links as of current is not really possible since LaunchUriAsync hates me.
    // why? no idea! doesn't work even if i run it on the UI thread!
    // or if I run it synchronously OR async! or do literally anything!
    // WinRT is evil. I don't even care why it's broken anymore
    // i figure it's better for it to do nothing than to crash with a general purpose exception that it
    // doesn't explain, so we're back to a no-op. damn you microsoft and your awful awful async garbage
}

bool Host::CopyTextToClipboard(std::string_view text)
{
  return false;
}

void Host::OnPerformanceCountersUpdated()
{
  // noop
}

void Host::OnGameChanged(const std::string& disc_path, const std::string& game_serial, const std::string& game_name)
{
  VERBOSE_LOG("Host::OnGameChanged(\"{}\", \"{}\", \"{}\")", disc_path, game_serial, game_name);
}

void Host::OnAchievementsLoginRequested(Achievements::LoginRequestReason reason)
{
  if (reason == Achievements::LoginRequestReason::TokenInvalid) {
    Host::AddIconOSDMessage("uwp_achievements_login_requested", ICON_PF_INFORMATION,
                            "RetroAchievements token is invalid, displaying login window.", 5.0f);
  }
  FullscreenUI::OpenAchievementsLoginWindow();
}

void Host::OnAchievementsLoginSuccess(const char* username, u32 points, u32 sc_points, u32 unread_messages)
{
  Host::AddIconOSDMessage("uwp_achievements_login_success", ICON_FA_TROPHY,
                          fmt::format("Logged in as \"{}\"! Points: {} ({} softcore)", username, points, sc_points), 5.0f);
  if (unread_messages)
  {
    Host::AddIconOSDMessage("uwp_achievements_login_success_unreads", ICON_FA_ENVELOPE,
                            fmt::format("You have {} unread messages.", unread_messages), 5.0f);
  }
}

void Host::OnAchievementsRefreshed()
{
  // noop
}

void Host::OnAchievementsHardcoreModeChanged(bool enabled)
{
  // these had icons but random icons seem to just not work with duckstation
  // for what would appear to be zero reason
  if (enabled)
  {
    Host::AddKeyedOSDMessage("uwp_achievements_hardcore_enabled", "Hardcore mode enabled! Good luck..", 7.5f);
  }
  else
  {
    Host::AddKeyedOSDMessage("uwp_achievements_hardcore_enabled", "Hardcore mode disabled. Safety, at last..", 7.5f);
  }
}

void Host::SetMouseMode(bool relative, bool hide_cursor)
{
  // noop
}

void Host::PumpMessagesOnCPUThread()
{
  WinRTHost::ProcessCPUThreadEvents(false);
  //NoGUIHost::ProcessCPUThreadPlatformMessages(); // TODO: May need something like this
}

bool Host::IsFullscreen()
{
  return true;
}

void Host::SetFullscreen(bool enabled)
{

}

void Host::LoadSettings(SettingsInterface& si, std::unique_lock<std::mutex>& lock)
{
}

void Host::CheckForSettingsChanges(const Settings& old_settings)
{
}

void Host::CommitBaseSettingChanges()
{
  WinRTHost::SaveSettings();
}

void Host::OnCoverDownloaderOpenRequested()
{
    // no-op
}

bool Host::ShouldPreferHostFileSelector()
{
  return false;
}

void Host::OpenHostFileSelectorAsync(std::string_view title, bool select_directory, FileSelectorCallback callback,
                                     FileSelectorFilters filters /* = FileSelectorFilters() */,
                                     std::string_view initial_directory /* = std::string_view() */)
{
  callback(std::string());
}

std::optional<WindowInfo> Host::GetTopLevelWindowInfo()
{
  return WinRTHost::GetPlatformWindowInfo();
}

void Host::RequestExitBigPicture()
{
  // Big Picture is the only UI on Xbox: leaving it means leaving the app.
  Host::RequestExitApplication(g_settings.save_state_on_exit);
}

void Host::RequestExitApplication(bool save_state_if_running)
{
  if (::System::IsValid())
  {
    Host::RunOnCPUThread([save_state_if_running]() { ::System::ShutdownSystem(save_state_if_running); });
  }

  // clear the running flag, this'll break out of the main CPU loop once the VM is shutdown.
  WinRTHost::s_running.store(false, std::memory_order_release);
}

void Host::RequestSystemShutdown(bool allow_confirm, bool save_state)
{
  if (::System::IsValid())
  {
    Host::RunOnCPUThread([save_state]() { ::System::ShutdownSystem(save_state); });
  }
}

std::optional<u32> InputManager::ConvertHostKeyboardStringToCode(std::string_view str)
{
  std::optional<DWORD> converted(Win32KeyNames::GetKeyCodeForName(str));
  return converted.has_value() ? std::optional<u32>(static_cast<u32>(converted.value())) : std::nullopt;

}

std::optional<std::string> InputManager::ConvertHostKeyboardCodeToString(u32 code)
{
  const char* converted = Win32KeyNames::GetKeyName(code);
  return converted ? std::optional<std::string>(converted) : std::nullopt;
}

const char* InputManager::ConvertHostKeyboardCodeToIcon(u32 code)
{
  return nullptr;
}

WinRTHost::AsyncOpProgressCallback::AsyncOpProgressCallback(std::string name)
  : ProgressCallback(), m_name(std::move(name))
{
  ImGuiFullscreen::OpenBackgroundProgressDialog(m_name.c_str(), "", 0, 100, 0);
}

WinRTHost::AsyncOpProgressCallback::~AsyncOpProgressCallback()
{
  ImGuiFullscreen::CloseBackgroundProgressDialog(m_name.c_str());
}

void WinRTHost::AsyncOpProgressCallback::PushState()
{
  ProgressCallback::PushState();
}

void WinRTHost::AsyncOpProgressCallback::PopState()
{
  ProgressCallback::PopState();
  Redraw(true);
}

void WinRTHost::AsyncOpProgressCallback::SetCancellable(bool cancellable)
{
  ProgressCallback::SetCancellable(cancellable);
  Redraw(true);
}

void WinRTHost::AsyncOpProgressCallback::SetTitle(const std::string_view title)
{
  // todo?
}

void WinRTHost::AsyncOpProgressCallback::SetStatusText(const std::string_view text)
{
  ProgressCallback::SetStatusText(text);
  Redraw(true);
}

void WinRTHost::AsyncOpProgressCallback::SetProgressRange(u32 range)
{
  u32 last_range = m_progress_range;

  ProgressCallback::SetProgressRange(range);

  if (m_progress_range != last_range)
    Redraw(false);
}

void WinRTHost::AsyncOpProgressCallback::SetProgressValue(u32 value)
{
  u32 lastValue = m_progress_value;

  ProgressCallback::SetProgressValue(value);

  if (m_progress_value != lastValue)
    Redraw(false);
}

void WinRTHost::AsyncOpProgressCallback::Redraw(bool force)
{
  const int percent =
    static_cast<int>((static_cast<float>(m_progress_value) / static_cast<float>(m_progress_range)) * 100.0f);
  if (percent == m_last_progress_percent && !force)
    return;

  m_last_progress_percent = percent;
  ImGuiFullscreen::UpdateBackgroundProgressDialog(m_name.c_str(), m_status_text, 0, 100, percent);
}

void WinRTHost::AsyncOpProgressCallback::DisplayError(const std::string_view message)
{
  ERROR_LOG("{}", message);
  Host::ReportErrorAsync("Error", message);
}

void WinRTHost::AsyncOpProgressCallback::DisplayWarning(const std::string_view message)
{
  WARNING_LOG("{}", message);
}

void WinRTHost::AsyncOpProgressCallback::DisplayInformation(const std::string_view message)
{
  INFO_LOG("{}", message);
}

void WinRTHost::AsyncOpProgressCallback::DisplayDebugMessage(const std::string_view message)
{
  DEBUG_LOG("{}", message);
}

void WinRTHost::AsyncOpProgressCallback::ModalError(const std::string_view message)
{
  ERROR_LOG("{}", message);
  Host::ReportErrorAsync("Error", message);
}

bool WinRTHost::AsyncOpProgressCallback::ModalConfirmation(const std::string_view message)
{
  return false;
}

void WinRTHost::AsyncOpProgressCallback::ModalInformation(const std::string_view message)
{
  INFO_LOG("{}", message);
}

void WinRTHost::AsyncOpProgressCallback::SetCancelled()
{
  if (m_cancellable)
    m_cancelled = true;
}

BEGIN_HOTKEY_LIST(g_host_hotkeys)
END_HOTKEY_LIST()


struct App : implements<App, IFrameworkViewSource, IFrameworkView>
{
  std::thread m_cpu_thread;
  winrt::hstring m_launchOnExit;
  std::string m_home;
  std::string m_bootPath;

  IFrameworkView CreateView() { return *this; }

  void OnSuspending(const IInspectable&, const winrt::Windows::ApplicationModel::SuspendingEventArgs& args)
  {
    // Xbox suspends apps when backgrounded and may terminate without warning.
    // Save settings while we still have ~5 seconds.
    auto deferral = args.SuspendingOperation().GetDeferral();
    WinRTHost::SaveSettings();
    deferral.Complete();
  }

  void Initialize(CoreApplicationView const& v)
  {
    v.Activated({this, &App::OnActivate});
    CoreApplication::Suspending({this, &App::OnSuspending});

    // Setup folders
    const std::string program_path = FileSystem::GetProgramPath();

    EmuFolders::AppRoot = Path::Canonicalize(Path::GetDirectory(program_path));
    EmuFolders::Resources = Path::Combine(EmuFolders::AppRoot, "resources");
    EmuFolders::DataRoot = UWP::GetLocalFolder();

    namespace WGI = winrt::Windows::Gaming::Input;
    try
    {
        WGI::RawGameController::RawGameControllerAdded([](auto&&, const WGI::RawGameController raw_game_controller) {
          Host::RunOnCPUThread([]() { InputManager::ReloadDevices(); });
        });

        WGI::RawGameController::RawGameControllerRemoved([](auto&&, const WGI::RawGameController raw_game_controller) {
          Host::RunOnCPUThread([]() { InputManager::ReloadDevices(); });
        });
    }
    catch (winrt::hresult_error)
    {
    }

  }

  void OnActivate(const winrt::Windows::ApplicationModel::Core::CoreApplicationView&,
                  const winrt::Windows::ApplicationModel::Activation::IActivatedEventArgs& args)
  {
    std::stringstream filePath;

    if (args.Kind() == Windows::ApplicationModel::Activation::ActivationKind::Protocol)
    {
      auto protocolActivatedEventArgs{args.as<Windows::ApplicationModel::Activation::ProtocolActivatedEventArgs>()};
      auto query = protocolActivatedEventArgs.Uri().QueryParsed();

      for (uint32_t i = 0; i < query.Size(); i++)
      {
        auto arg = query.GetAt(i);

        // parse command line string
        if (arg.Name() == winrt::hstring(L"cmd"))
        {
          // GV: take the whole value as the path (the old parser dropped the spaces in file names).
          std::string argVal = winrt::to_string(arg.Value());

          // Strip an executable name in front, as other launchers send it.
          if (argVal.rfind("duckstation.exe", 0) == 0)
            argVal = argVal.substr(std::min<size_t>(16, argVal.size()));

          // Trim spaces and one pair of surrounding quotes.
          while (!argVal.empty() && (argVal.front() == ' ' || argVal.back() == ' '))
          {
            if (argVal.front() == ' ')
              argVal.erase(0, 1);
            else
              argVal.pop_back();
          }
          if (argVal.size() >= 2 && argVal.front() == '"' && argVal.back() == '"')
            argVal = argVal.substr(1, argVal.size() - 2);

          filePath << argVal;
        }
        else if (arg.Name() == winrt::hstring(L"home"))
        {
          // GV: the Game Vault folder on the player's drive: saves, BIOS and the log go there.
          m_home = winrt::to_string(arg.Value());
        }
        else if (arg.Name() == winrt::hstring(L"launchOnExit"))
        {
          // For if we want to return to a frontend
          m_launchOnExit = arg.Value();
        }
      }
    }

    BootGame(filePath.str());
  }

  void BootGame(std::string gamePath)
  {
    if (!gamePath.empty())
    {
      INFO_LOG("GV: starting {} (launchOnExit {})", gamePath, winrt::to_string(m_launchOnExit));
      SystemBootParameters params;
      params.filename = gamePath;
      WinRTHost::s_exit_when_game_closes.store(!m_launchOnExit.empty(), std::memory_order_release);
      Host::RunOnCPUThread([params = std::move(params), home = m_home]() mutable {
        if (!home.empty())
          WinRTHost::UseGameVaultHome(home);

        // A new launch while a game runs: close the old one first (without leaving the app).
        if (::System::IsValid())
        {
          const bool exit_flag = WinRTHost::s_exit_when_game_closes.exchange(false);
          ::System::ShutdownSystem(g_settings.save_state_on_exit);
          WinRTHost::s_exit_when_game_closes.store(exit_flag);
        }

        Error error;
        if (!::System::BootSystem(std::move(params), &error))
          Host::ReportErrorAsync("Failed to start game", error.GetDescription());
      });
    }
  }

  void Load(hstring const&) {}

  void Uninitialize() {}

  void Run() { 
    CoreWindow window = CoreWindow::GetForCurrentThread();
    WinRTHost::s_corewind = &window;
    window.Activate();

    auto navigation = winrt::Windows::UI::Core::SystemNavigationManager::GetForCurrentView();
    navigation.BackRequested([](const winrt::Windows::Foundation::IInspectable&,
                                const winrt::Windows::UI::Core::BackRequestedEventArgs& args) { args.Handled(true); });

    GAMING_DEVICE_MODEL_INFORMATION gaming_device_info = {};
    GetGamingDeviceModelInformation(&gaming_device_info);
    WinRTHost::is_running_on_xbox = (gaming_device_info.vendorId == GAMING_DEVICE_VENDOR_ID_MICROSOFT);

    CrashHandler::Install(&Bus::CleanupMemoryMap);

    WinRTHost::InitializeConfig();

    // the rest of initialization happens on the CPU thread.
    WinRTHost::StartCPUThread();

    {
      const auto b = window.Bounds();
      const auto vb = ViewManagement::ApplicationView::GetForCurrentView().VisibleBounds();
      INFO_LOG("GV window {}x{} at {},{}; visible {}x{} at {},{}", b.Width, b.Height, b.X, b.Y, vb.Width, vb.Height,
               vb.X, vb.Y);
    }

    // GV test hook: LocalState\gv_input.txt plays pad presses for console tests from the PC, through the same
    // input path as a real XInput pad 0. Lines: "wait <ms>" or "press <button> [hold ms]"
    // "down <button>" / "up <button>" hold and release (for combos such as l3+r3).
    // Buttons: up down left right start back l3 r3 lb rb a b x y. Read once and deleted.
    {
      const std::string input_file = Path::Combine(EmuFolders::DataRoot, "gv_input.txt");
      if (std::optional<std::string> script = FileSystem::ReadFileToString(input_file.c_str()); script.has_value())
      {
        ::DeleteFileW(StringUtil::UTF8StringToWideString(input_file).c_str());
        std::thread([script = std::move(*script)]() {
          static constexpr const char* names[] = {"up", "down", "left", "right", "start", "back", "l3", "r3",
                                                  "lb", "rb",  "a",    "b",    "x",     "y"};
          std::istringstream lines(script);
          std::string cmd;
          while (lines >> cmd && WinRTHost::s_running.load())
          {
            if (cmd == "wait")
            {
              u32 ms = 0;
              lines >> ms;
              std::this_thread::sleep_for(std::chrono::milliseconds(ms));
            }
            else if (cmd == "down" || cmd == "up" || cmd == "press")
            {
              std::string button;
              lines >> button;
              static constexpr u16 masks[] = {
                XINPUT_GAMEPAD_DPAD_UP,       XINPUT_GAMEPAD_DPAD_DOWN,      XINPUT_GAMEPAD_DPAD_LEFT,
                XINPUT_GAMEPAD_DPAD_RIGHT,    XINPUT_GAMEPAD_START,          XINPUT_GAMEPAD_BACK,
                XINPUT_GAMEPAD_LEFT_THUMB,    XINPUT_GAMEPAD_RIGHT_THUMB,    XINPUT_GAMEPAD_LEFT_SHOULDER,
                XINPUT_GAMEPAD_RIGHT_SHOULDER, XINPUT_GAMEPAD_A,             XINPUT_GAMEPAD_B,
                XINPUT_GAMEPAD_X,             XINPUT_GAMEPAD_Y};
              u32 index = 0;
              while (index < std::size(names) && button != names[index])
                index++;
              if (index == std::size(names))
              {
                WARNING_LOG("GV input: unknown button {}", button);
                continue;
              }
              u32 hold = 120;
              if (cmd == "press" && lines.peek() == ' ')
              {
                std::string rest;
                std::getline(lines, rest);
                if (const int v = std::atoi(rest.c_str()); v > 0)
                  hold = static_cast<u32>(v);
              }
              INFO_LOG("GV input: {} {}", cmd, button);
              if (cmd != "up")
                GVSetTestButtons(GVGetTestButtons() | masks[index]);
              if (cmd == "press")
                std::this_thread::sleep_for(std::chrono::milliseconds(hold));
              if (cmd != "down")
                GVSetTestButtons(GVGetTestButtons() & ~masks[index]);
              std::this_thread::sleep_for(std::chrono::milliseconds(cmd == "press" ? 150 : 50));
            }
          }
          INFO_LOG("GV input: script done");
        }).detach();
      }
    }

    // GV test hook: LocalState\gv_boot.txt holds a game path (first line); it is read once and deleted.
    {
      const std::string boot_file = Path::Combine(EmuFolders::DataRoot, "gv_boot.txt");
      if (std::optional<std::string> boot = FileSystem::ReadFileToString(boot_file.c_str()); boot.has_value())
      {
        ::DeleteFileW(StringUtil::UTF8StringToWideString(boot_file).c_str());
        // Later lines: "home=<folder>" and "launchOnExit=<uri>", like the gamevault-ps1: link.
        std::istringstream boot_lines(*boot);
        std::string extra;
        std::getline(boot_lines, extra);
        while (std::getline(boot_lines, extra))
        {
          while (!extra.empty() && (extra.back() == '\r' || extra.back() == ' '))
            extra.pop_back();
          if (extra.rfind("home=", 0) == 0)
            m_home = extra.substr(5);
          else if (extra == "keeplog")
            WinRTHost::s_keep_local_log = true;
          else if (extra.rfind("launchOnExit=", 0) == 0)
            m_launchOnExit = winrt::to_hstring(extra.substr(13));
        }
        std::string line = boot->substr(0, boot->find_first_of("\r\n"));
        if (!line.empty() && !Path::IsAbsolute(line))
          line = Path::Combine(EmuFolders::DataRoot, line);
        BootGame(std::move(line));
      }
    }

    // previously, when running on Windows, the emulator would run at 1080p stretched no matter what.
    // now, when running on Windows, it will automatically enter fullscreen and dynamically size the
    // viewport with the window size. it will also scale the OSD to a reasonable size
    if (!WinRTHost::is_running_on_xbox)
    {
      ViewManagement::ApplicationView::GetForCurrentView().TryEnterFullScreenMode();
      window.SizeChanged([&](const auto&, const WindowSizeChangedEventArgs& args) {
        auto new_size = args.Size();

        WinRTHost::ProcessPlatformWindowResize((s32)new_size.Width, (s32)new_size.Height, 1.0f);

        // map the OSD scale linearly to a scale where a scale of 2.0 (200%) is equal to 1080p, and a scale of 1.0 (100%)
        // is equal to 540p, then clamp that between those two. we only do this on Windows because it's the only platform
        // that it makes sense to do so on; Xbox users should adjust manually for their TV sizes and such.

        float osd_scale = std::clamp((1.0f + ((new_size.Height - 540.0f) / (1080.0f - 540.0f)) * (2.0f - 1.0f)), 1.0f, 2.0f);

        ImGuiManager::SetGlobalScale(osd_scale);
      });
    }

    // Refresh inputs
    window.Dispatcher().RunAsync(CoreDispatcherPriority::Normal, []() {
      Sleep(500);
      InputManager::ReloadDevices();
    });


    while (WinRTHost::s_running.load())
    {
        window.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    WinRTHost::CancelAsyncOp();

    if (m_launchOnExit.empty() && WinRTHost::s_return_to_vault.load(std::memory_order_acquire))
      m_launchOnExit = L"gamevault:?from=ps1";

	if (!m_launchOnExit.empty())
    {
      winrt::Windows::Foundation::Uri m_uri{m_launchOnExit};
      auto asyncOperation = winrt::Windows::System::Launcher::LaunchUriAsync(m_uri);
      asyncOperation.Completed([](winrt::Windows::Foundation::IAsyncOperation<bool> const& sender,
                                  winrt::Windows::Foundation::AsyncStatus const asyncStatus) {
        WinRTHost::SaveSettings();
        WinRTHost::StopCPUThread();
        CoreApplication::Exit();
        return;
      });
    }
    else
    {
      WinRTHost::SaveSettings();
      WinRTHost::StopCPUThread();
      CoreApplication::Exit();
    }

    // Ensure log is flushed.
    Log::SetFileOutputParams(false, nullptr);

    // Flush settings via destructor if dirty.
    WinRTHost::SaveSettings();
  }

  void SetWindow(CoreWindow const& window) { window.CharacterReceived({this, &App::OnKeyInput}); }


  void OnKeyInput(const IInspectable&, const winrt::Windows::UI::Core::CharacterReceivedEventArgs& args)
  {
    TRACE_LOG("Got key input with keycode: {}", args.KeyCode());
    ImGuiManager::AddCharacterInput(std::move(args.KeyCode()));
  }
};

int __stdcall wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
  winrt::init_apartment();

  CoreApplication::Run(make<App>());

  winrt::uninit_apartment();
}