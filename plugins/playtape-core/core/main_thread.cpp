#include "main_thread.hpp"

#include <QCoreApplication>
#include <QMetaObject>
#include <QThread>
#include <QTimer>

#include <atomic>

namespace playtape::core {

namespace {
std::atomic<MainThreadDispatch> g_dispatch{MainThreadDispatch::Queued};
}

void set_main_thread_dispatch(MainThreadDispatch mode)
{
	g_dispatch.store(mode);
}

MainThreadDispatch main_thread_dispatch()
{
	return g_dispatch.load();
}

bool is_main_thread()
{
	QCoreApplication *app = QCoreApplication::instance();
	return !app || QThread::currentThread() == app->thread();
}

void post_to_main(std::function<void()> fn)
{
	if (!fn) {
		return;
	}
	QCoreApplication *app = QCoreApplication::instance();
	if (g_dispatch.load() == MainThreadDispatch::Immediate || !app) {
		fn();
		return;
	}
	QMetaObject::invokeMethod(app, std::move(fn), Qt::QueuedConnection);
}

void post_to_main_delayed(int delay_ms, std::function<void()> fn)
{
	if (!fn) {
		return;
	}
	QCoreApplication *app = QCoreApplication::instance();
	if (!app) {
		return;
	}
	// The timer must be created on the main thread (it needs that thread's event loop).
	QMetaObject::invokeMethod(
		app,
		[app, delay_ms, fn = std::move(fn)]() mutable { QTimer::singleShot(delay_ms, app, std::move(fn)); },
		Qt::QueuedConnection);
}

} // namespace playtape::core
