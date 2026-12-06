-- Records every hook in variables of its own mod. Parameters come in as fields of self.
local Script = {}

local function record(game, server, event)
	local events = game:getMapVariable("events") or {}
	events[#events + 1] = event
	server:setMapVariable("events", events)
end

function Script:onGameStart(game, server)
	server:setMapVariable("shared", self.label)
	record(game, server, "gameStart")
end

function Script:onDayStart(game, server)
	server:setMapVariable("total", (game:getMapVariable("total") or 0) + self.step)
	record(game, server, "day" .. game:getCalendar():getCurrentDay())
end

function Script:onObjectVisited(game, server, visit)
	record(game, server, "visit")
	if self.ask then
		server:showQuestion{
			text = {append = {"question"}},
			components = {},
			onYes = function() server:giveResource(visit.player, LIBRARY:getResourceByName("gold"), 100) end,
		}
	end
end

return Script
