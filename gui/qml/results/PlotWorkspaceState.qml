import QtQuick

QtObject {
	id: root
	property var controller
	property var projectWorkspaceState
	signal workspaceImageExportRequested(string imagePath, string targetPath)
	property color colorBlue: "#3b82f6"
	property color colorAccent: "#64748b"
	property bool workspaceVisible: false
	property int rows: 2
	property int columns: 2
	property int maximizedTile: -1
	property bool syncX: false
	property url exportPath
	property var savedLayouts: controller ? controller.plotWorkspaceLayoutNames() : []
	property string layoutName: ""
	property var runs: []
	property var loadingRunIds: ({})
	property int maximumRuns: 10
	property var tileConfigurations: []
	property bool syncingX: false
	property var charts: []
	property string selectedLayout: ""
	property var expandedSignalCategories: ({})

	function signalCategory(signal) {
		var name = String(signal.name || "").toLowerCase()
		var unit = String(signal.unit || "").toLowerCase()
		if (/control|setpoint|reference|command|integrator|state/.test(name)) return "Control states"
		if (/frequency|rotor speed|speed ·|slip|angle|pll|delta/.test(name)) return "Frequency & Dynamics"
		if (/reactive power|reactive ·|active power|active ·|\bpower\b/.test(name)) return "Powers"
		if (/current|current magnitude/.test(name) || ["a", "ka", "ma"].includes(unit)) return "Currents"
		if (/voltage|voltage magnitude/.test(name) || ["v", "kv", "mv", "pu"].includes(unit)) return "Voltages"
		return "Other"
	}
	function isDpPhaseSignal(signal) {
		return /\bphase\s*[abc]\b/i.test(String(signal && signal.name || ""))
	}
	function signalPickerLabel(signal) {
		var name = String(signal.name || "")
		// Keep full component and terminal identity for branches and loads.
		// Reformatting around only the first bus hid the far end of lines and
		// made load-terminal phases look like duplicate bus signals.
		if (/^(?:Voltage|Current)(?: RMS)? .*\b(?:Load|Line|Transformer)\b/i.test(name)) return name
		var busMatch = name.match(/\b(?:bus|node)\s*[-_ ]?(\d+)\b/i)
		if (!busMatch) return name
		var busLabel = "Bus " + busMatch[1]
		if (/^Voltage RMS · pu · Node \d+$/i.test(name)) return busLabel
		var detail = name
			.replace(/\s*[-–·]\s*(?:bus|node)\s*[-_ ]?\d+\b/ig, "")
			.replace(/\b(?:at\s+)?(?:bus|node)\s*[-_ ]?\d+\b/ig, "")
			.replace(/^\s*(?:voltage|current)\s+(?:rms\s*)?/i, "")
			.replace(/^\s*(?:at\s+)?[·–-]\s*/, "")
			.replace(/^\s*at\s+/i, "")
			.replace(/\s+/g, " ")
			.trim()
		return busLabel + (detail ? " · " + detail : "")
	}
	function tileSignalIndex(index) {
		var config = tileConfiguration(index), signals = workspaceSignals(config.run)
		if (config.signal >= 0 && config.signal < signals.length) {
			if (workspaceRunMode(config.run) !== "DP" ||
				!isDpPhaseSignal(signals[config.signal])) return config.signal
		}
		var preferredPrefix = index === 0 ? "Voltage RMS ·"
			: (index === 1 ? "Current RMS ·" : "")
		for (var i = 0; preferredPrefix && i < signals.length; i++)
			if (String(signals[i].name || "").indexOf(preferredPrefix) === 0) return i
		if (workspaceRunMode(config.run) === "DP") {
			for (var j = 0; j < signals.length; j++)
				if (/^Voltage RMS ·|^Current RMS ·/.test(String(signals[j].name || ""))) return j
		}
		return signals.length ? 0 : -1
	}
	function signalBusNumber(signal) {
		var name = String(signal.name || "")
		var match = name.match(/\b(?:bus|node)\s*[-_ ]?(\d+)\b/i)
		return match ? Number(match[1]) : 2147483647
	}
	function toggleSignalCategory(pickerScope, category) {
		var expanded = Object.assign({}, expandedSignalCategories)
		var key = pickerScope + "|" + category
		expanded[key] = !expanded[key]
		expandedSignalCategories = expanded
	}
	function signalPickerModel(signals, allowedIndices, pickerScope, mode) {
		var source = signals || [], categories = ["Voltages", "Currents", "Powers", "Control states", "Frequency & Dynamics", "Other"]
		var selected = null
		if (allowedIndices instanceof Array) {
			selected = ({})
			for (var ai = 0; ai < allowedIndices.length; ai++) selected[String(allowedIndices[ai])] = true
		}
		var result = []
		for (var ci = 0; ci < categories.length; ci++) {
			var category = categories[ci], entries = []
			for (var si = 0; si < source.length; si++) {
				if (selected && !selected[String(si)]) continue
				if (mode === "DP" && isDpPhaseSignal(source[si])) continue
				if (signalCategory(source[si]) !== category) continue
				entries.push({signalIndex:si, signal:source[si]})
			}
			if (!entries.length) continue
			var categoryKey = pickerScope + "|" + category
			var expanded = expandedSignalCategories[categoryKey] === true
			result.push({kind:"category", key:categoryKey, expanded:expanded, label:category, count:entries.length})
			if (!expanded) continue
			entries.sort(function(a, b) {
				var busOrder = signalBusNumber(a.signal) - signalBusNumber(b.signal)
				if (busOrder) return busOrder
				var aName = signalPickerLabel(a.signal).toLowerCase()
				var bName = signalPickerLabel(b.signal).toLowerCase()
				return aName < bName ? -1 : (aName > bName ? 1 : 0)
			})
			for (var ei = 0; ei < entries.length; ei++) {
				var entry = entries[ei], signal = entry.signal
				result.push({kind:"signal", signalIndex:entry.signalIndex,
					label:signalPickerLabel(signal) || ("Signal " + (entry.signalIndex + 1)),
					unit:String(signal.unit || "")})
			}
		}
		return result
	}
	function signalPickerIndex(items, signalIndex) {
		for (var i = 0; i < (items || []).length; i++)
			if (items[i].kind === "signal" && Number(items[i].signalIndex) === Number(signalIndex)) return i
		return -1
	}
	function firstSignalPickerIndex(items) {
		for (var i = 0; i < (items || []).length; i++)
			if (items[i].kind === "signal") return i
		return -1
	}
	function workspaceSignalPickerModel(runIndex, pickerScope) {
		return signalPickerModel(workspaceSignals(runIndex), null, pickerScope, workspaceRunMode(runIndex))
	}
	function workspaceOverlayPickerModel(tileIndex) {
		var config = tileConfiguration(tileIndex)
		return signalPickerModel(workspaceSignals(config.run), tileOverlayOptions(tileIndex).map(function(option) { return option.index }), "tile-" + tileIndex + "-overlay", workspaceRunMode(config.run))
	}
	function pickerSignalIndex(items, pickerIndex) {
		return pickerIndex >= 0 && pickerIndex < (items || []).length && items[pickerIndex].kind === "signal"
			? Number(items[pickerIndex].signalIndex) : -1
	}

	function recordPlotRun() {
		var result = controller.results || {}
		var runId = result.runId || ""
		var initResult = result.powerFlowInitialization || {}
		if (!runId || (!((result.plotSeries || []).length) && !((result.voltagePu || []).length) &&
			!((initResult.voltagePu || []).length)) ||
			(runs.length > 0 && runs[0].runId === runId)) return
		var previousRuns = runs.slice(0)
		var previousAssets = workspaceRunAssetsFor(previousRuns)
		var resultReference = controller.archivePlotRunSnapshot(runId, result)
		var updated = [{runId: runId, sequence: result.runSequence || 0,
			mode: result.mode || controller.mode, templateId: controller.templateId,
			resultReference: resultReference, available: true, loaded: true, result: result}]
		for (var i = 0; i < previousRuns.length && updated.length < maximumRuns; i++) {
			if (previousRuns[i].runId === runId) continue
			var previous = previousRuns[i]
			if (previous.resultReference) {
				updated.push({runId: previous.runId, sequence: previous.sequence,
					mode: previous.mode, templateId: previous.templateId,
					resultReference: previous.resultReference, available: previous.available,
					loaded: false, result: {}})
			} else updated.push(previous)
		}
		var updatedAssets = workspaceRunAssetsFor(updated)
		var remappedConfigurations = tileConfigurations.slice(0)
		for (var ci = 0; ci < remappedConfigurations.length; ci++) {
			if (!remappedConfigurations[ci]) continue
			var config = remappedConfigurations[ci], remapped = {}
			for (var key in config) remapped[key] = config[key]
			for (var ri = 0; ri < 2; ri++) {
				var runKey = ri === 0 ? "run" : "compareRun"
				if (remapped[runKey] === undefined) continue
				var oldIndex = Number(remapped[runKey])
				if (oldIndex < 0 || oldIndex >= previousAssets.length) continue
				var oldAsset = previousAssets[oldIndex], newIndex = -1
				if (oldAsset) {
					var previousRunId = previousRuns[oldAsset.runIndex].runId
					for (var ui = 0; ui < updatedAssets.length; ui++) {
						var candidate = updatedAssets[ui]
						if (candidate.kind === oldAsset.kind &&
							updated[candidate.runIndex].runId === previousRunId) { newIndex = ui; break }
					}
				}
				remapped[runKey] = newIndex >= 0 ? newIndex : (runKey === "compareRun" ? -1 : 0)
			}
			remappedConfigurations[ci] = remapped
		}
		runs = updated
		loadingRunIds = ({})
		tileConfigurations = remappedConfigurations
		projectWorkspaceState.persist()
	}

	function workspaceRunLabels() {
		var labels = [], assets = workspaceRunAssets()
		for (var i = 0; i < assets.length; i++) labels.push(assets[i].label)
		return labels
	}
	function workspaceRunAssetsFor(runs) {
		var assets = []
		for (var i = 0; i < runs.length; i++) {
			var run = runs[i], prefix = "Run " + run.sequence
			if (run.mode === "DP" || run.mode === "EMT")
				assets.push({runIndex:i, kind:"pf-init", mode:"PF", label:prefix + " - PF Init"})
			assets.push({runIndex:i, kind:"main", mode:run.mode,
				label:prefix + " - " + run.mode})
		}
		return assets
	}
	function workspaceRunAssets() { return workspaceRunAssetsFor(runs) }
	function workspaceRunResult(index) {
		var assets = workspaceRunAssets()
		if (index >= 0 && index < assets.length) {
			var asset = assets[index], run = runs[asset.runIndex]
			if (run.loaded) return run.result || {}
			return {}
		}
		return controller.results || {}
	}
	function requestWorkspaceRunSnapshot(index) {
		var assets = workspaceRunAssets()
		if (!workspaceVisible || index < 0 || index >= assets.length) return
		var asset = assets[index], run = runs[asset.runIndex]
		if (!run || run.loaded || !run.available || !run.resultReference ||
			loadingRunIds[run.runId]) return
		var loading = {}
		for (var runId in loadingRunIds) loading[runId] = loadingRunIds[runId]
		loading[run.runId] = true
		loadingRunIds = loading
		controller.loadPlotRunSnapshotAsync(run.runId, run.resultReference)
	}
	function requestVisibleWorkspaceRunSnapshots() {
		var count = rows * columns
		for (var tileIndex = 0; tileIndex < count; tileIndex++) {
			var config = tileConfiguration(tileIndex)
			requestWorkspaceRunSnapshot(config.run)
			if (config.compareRun >= 0)
				requestWorkspaceRunSnapshot(config.compareRun)
		}
	}
	function acceptPlotRunSnapshot(runId, result, error) {
		var updated = runs.slice(0), found = false
		var loading = {}
		for (var id in loadingRunIds) loading[id] = loadingRunIds[id]
		delete loading[runId]
		loadingRunIds = loading
		for (var i = 0; i < updated.length; i++) {
			if (updated[i].runId !== runId) continue
			var restored = updated[i]
			var valid = result && result.runId === runId
			updated[i] = {runId: restored.runId, sequence: restored.sequence,
				mode: restored.mode, templateId: restored.templateId,
				resultReference: restored.resultReference, available: valid,
				loaded: true, result: valid ? result : ({})}
			found = true
			break
		}
		if (!found) return
		runs = updated
		if (error) controller.appendLog(error)
		if (!updated[i].available)
			controller.appendLog("Archived plot data for run " + runId + " did not match its saved run ID.")
	}
	function workspaceRunMode(index) {
		var assets = workspaceRunAssets()
		return index >= 0 && index < assets.length ? assets[index].mode : controller.mode
	}
	function workspaceSignals(index) {
		var result = workspaceRunResult(index), mode = workspaceRunMode(index), list = []
		var assets = workspaceRunAssets()
		if (index >= 0 && index < assets.length && assets[index].kind === "pf-init")
			result = result.powerFlowInitialization || {}
		if (mode === "PF" || mode === "SP") {
			var labels = result.labels || []
			function add(name, unit, key, bars) {
				var values = result[key] || []
				if (!values.length) return
				list.push({name: name, unit: unit, values: values, times: [], labels: labels,
					barProfile: !!bars, busProfile: true})
			}
			add("Voltage magnitude", "pu", "voltagePu", true)
			add("Active power", "MW", "activePowerMw", true)
			add("Reactive power", "Mvar", "reactivePowerMvar", true)
			add("Load consumption", "MW", "loadConsumptionMw", true)
			return list
		}
		var series = result.plotSeries || []
		for (var s = 0; s < series.length; s++) {
			var item = series[s]
			list.push({name: item.name || ("Signal " + (s + 1)), unit: item.unit || "",
				values: item.values || [], times: item.times || [], labels: [],
				timeStart: Number(item.timeStart), timeEnd: Number(item.timeEnd),
				barProfile: false, busProfile: false})
		}
		return list
	}
	function tileConfiguration(index) {
		if (index < tileConfigurations.length && tileConfigurations[index])
			return tileConfigurations[index]
		var assets = workspaceRunAssets()
		var defaultRun = assets.length > 1 && assets[0].kind === "pf-init" ? 1 : 0
		var signals = workspaceSignals(defaultRun)
		var preferredPrefix = index === 0 ? "Voltage RMS ·"
			: (index === 1 ? "Current RMS ·" : "")
		var preferredSignal = -1
		for (var i = 0; preferredPrefix && i < signals.length; i++)
			if (String(signals[i].name || "").indexOf(preferredPrefix) === 0) {
				preferredSignal = i
				break
			}
		if (preferredSignal < 0 && workspaceRunMode(defaultRun) === "DP")
			for (var dpIndex = 0; dpIndex < signals.length; dpIndex++)
				if (!isDpPhaseSignal(signals[dpIndex])) {
					preferredSignal = dpIndex
					break
				}
		return {run: defaultRun,
			signal: preferredSignal >= 0 ? preferredSignal : Math.min(index, Math.max(0, signals.length - 1)),
			overlay: -1, compareRun: -1, title: ""}
	}
	function setTileConfiguration(index, key, value) {
		var updated = tileConfigurations.slice(0)
		while (updated.length <= index) updated.push(null)
		var config = tileConfiguration(index), copy = {}
		for (var existingKey in config) copy[existingKey] = config[existingKey]
		copy[key] = value
		updated[index] = copy
		tileConfigurations = updated
		if (key === "run" || key === "compareRun")
			requestWorkspaceRunSnapshot(Number(value))
		projectWorkspaceState.persist()
	}
	function tileSignal(index) {
		var config = tileConfiguration(index), signals = workspaceSignals(config.run)
		var signalIndex = tileSignalIndex(index)
		return signalIndex >= 0 && signalIndex < signals.length ? signals[signalIndex]
			: {name: "Simulation output", unit: "", values: [], times: [], labels: [], barProfile: false, busProfile: false}
	}
	function tileOverlayOptions(index) {
		var config = tileConfiguration(index), signals = workspaceSignals(config.run)
		var primary = tileSignal(index), options = []
		var primaryIndex = tileSignalIndex(index)
		if (primary.barProfile) return options
		for (var i = 0; i < signals.length; i++)
			if (i !== primaryIndex && signals[i].unit === primary.unit && !signals[i].barProfile &&
				(workspaceRunMode(config.run) !== "DP" || !isDpPhaseSignal(signals[i])))
				options.push({index: i, name: signals[i].name})
		return options
	}
	function tileOverlaySignalIndices(index) {
		var config = tileConfiguration(index)
		var selected = config.overlaySignals instanceof Array
			? config.overlaySignals.slice(0)
			: (config.overlay >= 0 ? [config.overlay] : [])
		if (workspaceRunMode(config.run) !== "DP") return selected
		var signals = workspaceSignals(config.run)
		return selected.filter(function(signalIndex) {
			return signalIndex >= 0 && signalIndex < signals.length &&
				!isDpPhaseSignal(signals[signalIndex])
		})
	}
	function addTileOverlay(index, signalIndex) {
		var options = tileOverlayOptions(index), isAvailable = false
		for (var i = 0; i < options.length; i++)
			if (options[i].index === signalIndex) isAvailable = true
		if (!isAvailable) return false
		var selected = tileOverlaySignalIndices(index)
		if (selected.indexOf(signalIndex) >= 0) return false
		selected.push(signalIndex)
		setTileConfiguration(index, "overlaySignals", selected)
		setTileConfiguration(index, "overlay", -1)
		return true
	}
	function removeTileOverlay(index, signalIndex) {
		var selected = tileOverlaySignalIndices(index), position = selected.indexOf(signalIndex)
		if (position < 0) return
		selected.splice(position, 1)
		setTileConfiguration(index, "overlaySignals", selected)
	}
	function setTileOverlayColor(index, signalIndex, color) {
		var colors = tileConfiguration(index).overlayColors || {}, updatedColors = {}
		for (var key in colors) updatedColors[key] = colors[key]
		updatedColors[String(signalIndex)] = color
		setTileConfiguration(index, "overlayColors", updatedColors)
	}
	function tileOverlayColorName(index, signalIndex) {
		var config = tileConfiguration(index), colors = config.overlayColors || {}
		if (colors[String(signalIndex)]) return colors[String(signalIndex)]
		var selected = tileOverlaySignalIndices(index), position = selected.indexOf(signalIndex)
		if (position <= 0) return config.overlayColor || "Orange"
		return ["Orange", "Purple", "Blue", "Green", "Accent"][position % 5]
	}
	function signalTimeBounds(signal) {
		var times = signal ? signal.times || [] : []
		if (times.length < 2) return {valid: false, start: 0, end: 0}
		var first = isFinite(Number(signal.timeStart))
			? Number(signal.timeStart) : Number(times[0])
		var last = isFinite(Number(signal.timeEnd))
			? Number(signal.timeEnd) : Number(times[times.length - 1])
		if (!isFinite(first) || !isFinite(last) || last <= first)
			return {valid: false, start: 0, end: 0}
		return {valid: true, start: first, end: last}
	}
	function normalizedTimeRange(signal, startTime, endTime) {
		var bounds = signalTimeBounds(signal), start = Number(startTime), end = Number(endTime)
		if (!bounds.valid || !isFinite(start) || !isFinite(end) || start >= end ||
			start < bounds.start || end > bounds.end) return {valid: false, start: 0, end: 1}
		var span = bounds.end - bounds.start
		return {valid: true, start: (start - bounds.start) / span, end: (end - bounds.start) / span}
	}
	function plotTimeAtView(chart, signal, isEnd) {
		var bounds = signalTimeBounds(signal)
		if (!bounds.valid) return ""
		var fraction = isEnd ? chart.xViewEnd : chart.xViewStart
		var value = bounds.start + fraction * (bounds.end - bounds.start)
		return Number(value.toPrecision(6)).toString()
	}
	function applyTileTimeRange(index, chart, startTime, endTime) {
		var range = normalizedTimeRange(tileSignal(index), startTime, endTime)
		if (!range.valid) return false
		chart.xViewStart = range.start
		chart.xViewEnd = range.end
		setTileConfiguration(index, "timeRangeStart", Number(startTime))
		setTileConfiguration(index, "timeRangeEnd", Number(endTime))
		return true
	}
	function restoreTileTimeRange(index, chart) {
		var config = tileConfiguration(index)
		if (config.timeRangeStart === undefined || config.timeRangeEnd === undefined) return
		var range = normalizedTimeRange(tileSignal(index), config.timeRangeStart, config.timeRangeEnd)
		if (range.valid) { chart.xViewStart = range.start; chart.xViewEnd = range.end }
		else chart.resetView()
	}
	function clearTileTimeRange(index, chart) {
		var updated = tileConfigurations.slice(0), config = tileConfiguration(index), copy = {}
		for (var key in config) copy[key] = config[key]
		copy.timeRangeStart = null
		copy.timeRangeEnd = null
		updated[index] = copy
		tileConfigurations = updated
		if (chart) chart.resetView()
		projectWorkspaceState.persist()
	}
	function resetTileZoom(index, chart) {
		// Reset only this chart. Keep the run and selected signal intact, and do
		// not let synchronized X axes fan the reset out to every other tile.
		var wasSyncing = syncingX
		syncingX = true
		chart.resetView()
		syncingX = wasSyncing
		var updated = tileConfigurations.slice(0), config = tileConfiguration(index), copy = {}
		for (var key in config) copy[key] = config[key]
		copy.timeRangeStart = null
		copy.timeRangeEnd = null
		updated[index] = copy
		tileConfigurations = updated
	}
	function tileEmptyMessage(index) {
		var assets = workspaceRunAssets()
		if (!assets.length) return "Run a simulation to populate the workspace"
		var runIndex = tileConfiguration(index).run
		var asset = runIndex >= 0 && runIndex < assets.length ? assets[runIndex] : null
		var run = asset ? runs[asset.runIndex] : null
		if (run && !run.available)
			return "Archived results are unavailable. Run the simulation again."
		if (run && !run.loaded)
			return "Loading saved run…"
		return "No data for this signal"
	}
	function plotColorValue(name) {
		if (name === "Blue") return colorBlue
		if (name === "Orange") return "#d98b32"
		if (name === "Purple") return "#a65ad1"
		if (name === "Green") return "#28a86b"
		return colorAccent
	}
	function tileOverlays(index) {
		var config = tileConfiguration(index), primary = tileSignal(index), overlays = []
		var signals = workspaceSignals(config.run)
		var overlaySignals = tileOverlaySignalIndices(index)
		for (var selectedIndex = 0; selectedIndex < overlaySignals.length; selectedIndex++) {
			var signalIndex = Number(overlaySignals[selectedIndex])
			if (signalIndex < 0 || signalIndex >= signals.length || primary.barProfile ||
				signalIndex === config.signal || signals[signalIndex].unit !== primary.unit ||
				 signals[signalIndex].barProfile) continue
			var overlaySignal = signals[signalIndex]
			var colorName = tileOverlayColorName(index, signalIndex)
			overlays.push({name: overlaySignal.name, unit: overlaySignal.unit,
				values: overlaySignal.values, times: overlaySignal.times,
				labels: overlaySignal.labels || [], runIndex: config.run,
				color: plotColorValue(colorName)})
		}
		if (config.compareRun >= 0 && config.compareRun < workspaceRunAssets().length &&
			!primary.barProfile && config.compareRun !== config.run) {
			var compareSignals = workspaceSignals(config.compareRun), match = -1
			for (var i = 0; i < compareSignals.length; i++)
				if (compareSignals[i].name === primary.name && compareSignals[i].unit === primary.unit) { match = i; break }
			if (match >= 0) overlays.push({name: workspaceRunLabels()[config.compareRun] + " · " + compareSignals[match].name,
				unit: compareSignals[match].unit, values: compareSignals[match].values,
				times: compareSignals[match].times, labels: compareSignals[match].labels || [],
				runIndex: config.compareRun,
				color: plotColorValue(config.compareColor || "Green")})
		}
		return overlays
	}

	function csvColumns() {
		var csvColumns = [], count = rows * columns
		var runLabels = workspaceRunLabels()
		for (var i = 0; i < count; i++) {
			var config = tileConfiguration(i), signal = tileSignal(i)
			if (!signal.values || !signal.values.length) continue
			var runName = config.run >= 0 && config.run < runLabels.length ? runLabels[config.run] : "Current run"
			var title = config.title || signal.name
			csvColumns.push({run: runName, plot: title + " · " + signal.name, unit: signal.unit,
				values: signal.values, times: signal.times || [], labels: signal.labels || []})
			var overlays = tileOverlays(i)
			for (var oi = 0; oi < overlays.length; oi++) {
				var overlay = overlays[oi]
				var overlayRun = overlay.runIndex >= 0 && overlay.runIndex < runLabels.length
					? runLabels[overlay.runIndex] : runName
				csvColumns.push({run: overlayRun, plot: title + " · " + overlay.name, unit: overlay.unit,
					values: overlay.values, times: overlay.times || [], labels: overlay.labels || []})
			}
		}
		return csvColumns
	}

	function exportWorkspace(fileUrl) {
		var path = String(fileUrl)
		if (path.toLowerCase().endsWith(".csv"))
			return controller.exportPlotWorkspaceCsvAsync(path, csvColumns())
		var imagePath = controller.temporaryPlotWorkspaceImagePath()
		workspaceImageExportRequested(imagePath, path)
		return true
	}

	function saveCurrentPlotWorkspaceLayout() {
		var name = layoutName.trim()
		if (!name) return
		var tiles = []
		for (var i = 0; i < rows * columns; i++) {
			var config = tileConfiguration(i), copy = {}
			for (var key in config) copy[key] = config[key]
			tiles.push(copy)
		}
		controller.savePlotWorkspaceLayout(name, {
			rows: rows, columns: columns,
			tiles: tiles
		})
		savedLayouts = controller.plotWorkspaceLayoutNames()
		selectedLayout = name
	}
	function loadSelectedPlotWorkspaceLayout() {
		if (!selectedLayout) return
		var saved = controller.plotWorkspaceLayout(selectedLayout)
		if (!saved || !saved.rows || !saved.columns) return
		rows = Math.max(1, Math.min(6, Number(saved.rows)))
		columns = Math.max(1, Math.min(6, Number(saved.columns)))
		tileConfigurations = saved.tiles || []
		maximizedTile = -1
		projectWorkspaceState.persist()
	}
	function removeSelectedPlotWorkspaceLayout() {
		if (!selectedLayout) return
		controller.removePlotWorkspaceLayout(selectedLayout)
		savedLayouts = controller.plotWorkspaceLayoutNames()
		selectedLayout = savedLayouts.length ? savedLayouts[0] : ""
	}
	function registerWorkspaceChart(index, chart) {
		var updated = charts.slice(0)
		while (updated.length <= index) updated.push(null)
		updated[index] = chart
		charts = updated
	}
	function syncWorkspaceXRange(source, start, end) {
		if (!syncX || syncingX) return
		syncingX = true
		for (var i = 0; i < charts.length; i++) {
			var chart = charts[i]
			if (!chart || chart === source) continue
			chart.xViewStart = start
			chart.xViewEnd = end
		}
		syncingX = false
	}
}
