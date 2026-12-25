#pragma once
#include <QDir>
#include <QStringList>
#include <QTextStream>

class Controller;

// Runs one CLI command against `eq`. Returns the process exit code.
int runCli(Controller &eq, const QStringList &args, const QDir &cwd, QTextStream &out);
