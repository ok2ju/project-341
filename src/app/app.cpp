#include "app/app.h"

#include "core/log.h"
#include "core/names.h"

#include <SDL3/SDL.h>

#include <string>

namespace p341 {

int runApp(int /*argc*/, char ** /*argv*/) {
    // The log file sits in the settings folder (ADR 12).
    char *prefPath = SDL_GetPrefPath(kSettingsOrg, kSettingsApp);
    if (prefPath == nullptr) {
        logWarn(std::string("no settings folder, so no log file: ") + SDL_GetError());
    } else {
        const std::string logPath = std::string(prefPath) + kExecutableName + ".log";
        SDL_free(prefPath);
        if (!logOpenFile(logPath)) {
            logWarn("the log file does not open: " + logPath);
        }
    }

    logInfo(kDisplayName);
    return 0;
}

} // namespace p341
