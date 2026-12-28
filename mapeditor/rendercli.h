/*
 * rendercli.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include <QStringList>

bool isRenderCommand(int argc, char * argv[]);
/// Exit code: 0 all rendered, 1 some input failed, 2 invalid arguments.
int runRenderCommand(const QStringList & arguments);
