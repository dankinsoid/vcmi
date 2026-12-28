/*
 * rendercli.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"
#include "rendercli.h"
#include "editorstartup.h"
#include "graphics.h"
#include "helper.h"
#include "maphandler.h"

#include "../lib/GameLibrary.h"
#include "../lib/callback/EditorCallback.h"
#include "../lib/gameState/CGameState.h"
#include "../lib/mapping/CMap.h"
#include "../lib/serializer/CLoadFile.h"
#include "../lib/serializer/CMemorySerializer.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QPainter>

#include <cstring>
#include <iostream>

bool isRenderCommand(int argc, char * argv[])
{
	for(int i = 1; i < argc; ++i)
		if(std::strcmp(argv[i], "--render") == 0 || std::strncmp(argv[i], "--render=", 9) == 0)
			return true;
	return false;
}

namespace
{
void renderMap(const CMap & map, MapHandler & handler, const QString & outputPrefix)
{
	constexpr int tileSize = 32;
	handler.reset(&map);

	for(int z = 0; z < map.levels(); ++z)
	{
		QImage image(map.width * tileSize, map.height * tileSize, QImage::Format_RGB888);
		image.fill(Qt::black);
		QPainter painter(&image);

		for(int x = 0; x < map.width; ++x)
		{
			for(int y = 0; y < map.height; ++y)
			{
				handler.drawTerrainTile(painter, x, y, z, QPointF());
				handler.drawRiver(painter, x, y, z, QPointF());
				handler.drawRoad(painter, x, y, z, QPointF());
			}
		}

		std::set<const CGObjectInstance *> locked;
		handler.drawObjects(painter, QRectF(image.rect()), z, locked);
		painter.end();

		const QString fileName = QString("%1_L%2.png").arg(outputPrefix).arg(z);
		if(!image.save(fileName, "PNG"))
			throw std::runtime_error("Cannot save " + fileName.toStdString());
	}
}

/// Game state of a saved game; the server state that follows it in the file is not read
std::unique_ptr<CGameState> loadSave(const QString & path)
{
	CLoadFile file(qstringToPath(path));
	auto state = std::make_unique<CGameState>();
	auto chunk = file.openChunk(SaveFileFormat::CHUNK_GAMESTATE, state.get());
	state->loadGame(chunk->iser);
	state->preInit(LIBRARY);
	return state;
}
}

int runRenderCommand(const QStringList & arguments)
{
	QCommandLineParser parser;
	parser.setApplicationDescription("Render saved games (.vsgm1) and maps to PNG, one image per level.");
	parser.addHelpOption();
	parser.addOption({"render", "Write <dir>/<input name>_L<level>.png for every input file (no window).", "dir"});
	parser.addPositionalArgument("files", "Saved games or maps.", "files...");

	if(!parser.parse(arguments) || parser.isSet("help") || parser.value("render").isEmpty() || parser.positionalArguments().isEmpty())
	{
		std::cerr << parser.errorText().toStdString() << '\n' << parser.helpText().toStdString() << std::endl;
		return parser.isSet("help") ? 0 : 2;
	}

	const QDir outputDir(QFileInfo(parser.value("render")).absoluteFilePath());
	if(!outputDir.mkpath("."))
	{
		std::cerr << "Cannot create " << outputDir.path().toStdString() << std::endl;
		return 1;
	}

	QStringList inputs;
	for(const auto & file : parser.positionalArguments())
		inputs.push_back(QFileInfo(file).absoluteFilePath());

	EditorStartup startup;
	if(!startup.initFilesystem(false))
	{
		std::cerr << "Heroes III data or VCMI data was not found" << std::endl;
		return 1;
	}
	startup.initLibrary();

	Graphics renderGraphics;
	graphics = &renderGraphics;
	graphics->load();
	MapHandler handler;

	int result = 0;
	for(const auto & input : inputs)
	{
		const QFileInfo info(input);
		try
		{
			const QString prefix = outputDir.filePath(info.completeBaseName());
			if(info.suffix().compare("vsgm1", Qt::CaseInsensitive) == 0)
			{
				const auto state = loadSave(input);
				renderMap(state->getMap(), handler, prefix);
			}
			else
			{
				EditorCallback callback(nullptr);
				const auto map = Helper::openMapInternal(input, &callback);
				callback.setMap(map.get());
				renderMap(*map, handler, prefix);
			}
			std::cout << "\nrender: " << input.toStdString() << std::endl;
		}
		catch(const std::exception & e)
		{
			std::cerr << "\nrender failed: " << input.toStdString() << ": " << e.what() << std::endl;
			result = 1;
		}
	}
	graphics = nullptr;
	return result;
}
