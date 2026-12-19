#include "screen_factory.h"

#include "screen_live.h"
#include "screen_misc.h"
#include "screen_presets.h"
#include "screen_settings.h"
#include "screen_welcome_home.h"
#include "screen_wizard.h"

namespace ff {

std::unique_ptr<Screen> makeScreen(App& app, const Route& route) {
    switch (route.id) {
        case ScreenId::Welcome: return std::make_unique<WelcomeScreen>(app);
        case ScreenId::Home: return std::make_unique<HomeScreen>(app);
        case ScreenId::Wizard: return std::make_unique<WizardScreen>(app);
        case ScreenId::LiveTest: return std::make_unique<LiveTestScreen>(app);
        case ScreenId::Settings: return std::make_unique<SettingsScreen>(app);
        case ScreenId::SettingsDetail: return std::make_unique<SettingsDetailScreen>(app, route.arg);
        case ScreenId::TextEdit: return std::make_unique<TextEditScreen>(app, route.arg);
        case ScreenId::Backups: return std::make_unique<BackupsScreen>(app);
        case ScreenId::Presets: return std::make_unique<PresetsScreen>(app, route.arg);
        case ScreenId::Guide: return std::make_unique<GuideScreen>(app);
        case ScreenId::Advanced: return std::make_unique<AdvancedScreen>(app);
        case ScreenId::Diagnostics: return std::make_unique<DiagnosticsScreen>(app);
        case ScreenId::About: return std::make_unique<AboutScreen>(app);
        default: return std::make_unique<HomeScreen>(app);
    }
}

} // namespace ff
