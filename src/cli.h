#pragma once
#include <QDir>
#include <QStringList>
#include <QTextStream>

class Controller;
class Shell;

// Runs one CLI command against `eq`. `shell` is the running app's (live settings),
// or null when no instance runs: settings are then written for the next start.
// Returns the process exit code.
int runCli(Controller &eq, Shell *shell, const QStringList &args, const QDir &cwd, QTextStream &out);
