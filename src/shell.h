#pragma once
#include <QString>

// Empty on success. Failures are localised for display by the settings view.
QString createDesktopIcon();

// Invoked early, before instance locking or opening any player data. A
// nonnegative value is an installer command's exit status. -1 starts normally.
int installationCommand();
