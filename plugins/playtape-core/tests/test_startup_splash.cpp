#include "frontend/startup_splash.hpp"
#include "pt_check.hpp"

// REL-22: a slow first start must show a window, without stealing focus or disturbing autostart.
void run_startup_splash_tests()
{
	using playtape::frontend::show_startup_splash;

	// Autostart to tray (command line or setting) stays silent.
	PT_CHECK(!show_startup_splash(true, false, "starting"));
	PT_CHECK(!show_startup_splash(false, true, "starting"));

	const auto splash = show_startup_splash(false, false, "starting");
	PT_CHECK(splash && splash->isVisible());
	PT_CHECK(splash->message() == "starting");
	PT_CHECK(splash->testAttribute(Qt::WA_ShowWithoutActivating));
	PT_CHECK(!(splash->windowFlags() & Qt::WindowStaysOnTopHint));
}
