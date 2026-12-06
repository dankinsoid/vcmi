-- Runtime layer stacked over the handler table of a map script or an adventureEvent mod script (available here as the global Base).
-- Decorates the raw AdventureServer proxy with the blocking actions (showQuestion /
-- showRewardsMessage / startBattle / grantCreatures) and drives handlers as coroutines so those
-- actions can pause the script until the player replies. Returns a {run, resume, runWithoutPlayer, setParameters} driver;
-- other lookups (e.g. init) fall through to the handler table via __index.

local threads = {}
local nextId = 0
-- self of every handler: the handler table of a map script, the declared parameters of a mod script
local target = Base

-- host is the visited object of an object visit, town is the town of a town event; both are nil for player events
local function wrapServer(raw, player, host, town)
	local server = {}
	function server:showQuestion(opts)
		-- A HotA SHOW_QUESTION is always a yes/no prompt (mode 1), regardless of its image/exit code.
		raw:spawnDialog(player, opts.text, 1, opts.components or {})
		local answer = coroutine.yield()
		if answer == 1 then
			if opts.onYes then opts.onYes() end
		elseif answer == 0 then
			if opts.onNo then opts.onNo() end
		else
			if opts.onCancel then opts.onCancel() end
		end
	end
	function server:showRewardsMessage(messagePlayer, text, reward)
		raw:spawnDialog(messagePlayer, text, 0, {})
		coroutine.yield()
		if reward then reward() end
	end
	function server:startBattle(hero, slots)
		-- Reuses the visited event/pandora (an armed instance) as the opposing army: its garrison is
		-- replaced with the event's creatures and a battle starts. The coroutine pauses until it ends.
		if not host then
			error("startBattle needs a visited event or Pandora's Box to host the army", 2)
		end
		raw:spawnBattle(host, hero, slots)
		coroutine.yield()
	end
	-- MOD COMPATIBILITY: remove after 1.8 release - name used before the release, by maps and saves converted then
	server.startCombat = server.startBattle
	function server:grantCreatures(hero, creature, count)
		-- Creatures that do not fit into the hero's army wait in the visited object or in the town garrison
		-- while a garrison window is open. The coroutine pauses until it closes.
		if host then
			if raw:spawnCreatureGrant(host, hero, creature, count) then
				coroutine.yield()
				raw:discardArmy(host)
			end
		elseif town then
			if raw:spawnTownCreatureGrant(town, hero, creature, count) then
				coroutine.yield()
			end
		else
			raw:grantCreatures(hero, creature, count)
		end
	end
	-- Forward every other call to the real server proxy, rebinding self to the raw userdata.
	return setmetatable(server, {__index = function(_, key)
		local field = raw[key]
		if type(field) == "function" then
			return function(_, ...) return field(raw, ...) end
		end
		return field
	end})
end

-- Hooks without a player have nobody to answer a dialog and nothing to pause, so the actions that
-- wait for a player raise an error naming the hook
local function wrapServerWithoutPlayer(raw, hookName)
	local server = wrapServer(raw, nil, nil, nil)
	local function refuse(action)
		return function()
			error(action .. " waits for a player and can not be used in " .. hookName, 2)
		end
	end
	server.showQuestion = refuse("showQuestion")
	server.showRewardsMessage = refuse("showRewardsMessage")
	server.startBattle = refuse("startBattle")
	server.startCombat = server.startBattle
	return server
end

local function step(id, answer)
	local co = threads[id]
	if not co then return 0 end
	local ok, err = coroutine.resume(co, answer)
	if not ok then
		threads[id] = nil
		error(err)
	end
	if coroutine.status(co) == "dead" then
		threads[id] = nil
		return 0
	end
	return id
end

-- __index = Base lets non-driver lookups (init and any other handler the engine calls directly)
-- resolve to the map's own table, so this layer only adds run/resume.
return setmetatable({
	run = function(handlerName, player, host, town, game, raw, extra1, extra2)
		local server = wrapServer(raw, player, host, town)
		nextId = nextId + 1
		local id = nextId
		threads[id] = coroutine.create(function()
			Base[handlerName](target, game, server, extra1, extra2)
		end)
		return step(id, nil)
	end,
	resume = function(id, answer)
		return step(id, answer)
	end,
	runWithoutPlayer = function(hookName, game, raw, ...)
		Base[hookName](target, game, wrapServerWithoutPlayer(raw, hookName), ...)
	end,
	setParameters = function(parameters)
		target = setmetatable(parameters, {__index = Base})
	end,
}, {__index = Base})
