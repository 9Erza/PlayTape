#pragma once

// R-04: one thread for core services.
//
// Rule: public methods of ReplayController, CaptureStateManager, SmartClipManager, AudioManager,
// GameProfileManager and the listeners of GameDiscoveryService run on the Qt main thread.
// Work that starts elsewhere (WinEvent hook, process reconciliation, OBS hotkey thread) is
// handed over with post_to_main(). Delays use post_to_main_delayed() instead of sleeping threads.

#include <QtGlobal>

#include <functional>

namespace playtape::core {

enum class MainThreadDispatch {
	Queued,   // production: queued to the Qt main thread
	Immediate // unit tests: run inline on the calling thread (deterministic, no event loop)
};

void set_main_thread_dispatch(MainThreadDispatch mode);
MainThreadDispatch main_thread_dispatch();

bool is_main_thread();

// Runs fn on the main thread (or inline in Immediate mode / when no QCoreApplication exists).
void post_to_main(std::function<void()> fn);

// Runs fn on the main thread after delay_ms. Always timer based, also in Immediate mode, so a
// delayed action never fires synchronously. Without a QCoreApplication the call is dropped.
void post_to_main_delayed(int delay_ms, std::function<void()> fn);

} // namespace playtape::core

// Debug-only guard for main-thread-only entry points (compiled out with QT_NO_DEBUG).
#define PT_ASSERT_MAIN_THREAD()                                                                         \
	Q_ASSERT(::playtape::core::main_thread_dispatch() == ::playtape::core::MainThreadDispatch::Immediate || \
		 ::playtape::core::is_main_thread())
