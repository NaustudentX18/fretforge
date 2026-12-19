#pragma once
#include "app/app.h"

#include <memory>

namespace ff {

std::unique_ptr<Screen> makeScreen(App& app, const Route& route);

} // namespace ff
