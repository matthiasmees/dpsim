.pragma library

function diagramBuses(templateId, configuration, genericCxxExample) {
	function applyOrientationOverrides(buses) {
		var positions = configuration.diagramPositions || {}
		return buses.map(function(bus) {
			var saved = positions[bus.id]
			if (!saved) return bus
			var oriented = Object.assign({}, bus)
			if (saved.rotationDeg !== undefined) oriented.rotationDeg = saved.rotationDeg
			if (saved.flipHorizontal !== undefined) oriented.flipHorizontal = saved.flipHorizontal
			return oriented
		})
	}
	if (genericCxxExample) {
		var topology = configuration.genericTopology || {}
		return applyOrientationOverrides(topology.buses || [])
	}
	var buses = templateId === "ieee9-pf"
		? (configuration.layoutBuses || [])
		: (configuration.buses || [])
	if (templateId !== "hvdc-transmission") return applyOrientationOverrides(buses)
	var dcBuses = configuration.dcBuses || []
	var projected = buses.slice()
	for (var i = 0; i < dcBuses.length; i++) {
		var dcBus = dcBuses[i]
		projected.push({id:dcBus.id, name:dcBus.name || dcBus.id,
			x:dcBus.x, y:dcBus.y, kind:"dc-bus", domain:"DC",
			locked:false, nominalVoltageV:dcBus.nominalVoltageV || 0,
			rotationDeg:dcBus.rotationDeg || 0, flipHorizontal:dcBus.flipHorizontal || false})
	}
	return applyOrientationOverrides(projected)
}

function componentBlocks(templateId, configuration, genericCxxExample, busesById) {
	if (templateId === "emt3-canvas") {
		var nativeComponents = configuration.emt3Components || []
		var nativeBlocks = []
		for (var ni = 0; ni < nativeComponents.length; ni++) {
			var native = nativeComponents[ni]
			var ends = native.connections || []
			var oneTerminal = Number(native.terminalCount) === 1
			nativeBlocks.push({kind:native.kind, id:native.id, x:native.x, y:native.y,
				title:native.title || native.kind, terminalCount:native.terminalCount, rotationDeg:native.rotationDeg || 0,
				flipHorizontal:native.flipHorizontal || false,
				connections:ends, bus:oneTerminal ? (ends[0] || "") : "",
				from:!oneTerminal ? (ends[0] || "") : "", to:!oneTerminal ? (ends[1] || "") : "",
				fromBusPort:-1, toBusPort:-1, busPort:-1, removable:true,
				rotationSupported:true, editable:true, emt3:true})
		}
		return nativeBlocks
	}
	if (genericCxxExample) {
		var topology = configuration.genericTopology || {}
		var generic = topology.components || []
		var rendered = []
		for (var gi = 0; gi < generic.length; gi++) {
			var part = generic[gi]
			var title = part.title || part.name || part.id
			var modelTypeLower = String(part.modelType || "").toLowerCase()
			var identityLower = modelTypeLower + " " + String(part.name || part.title || part.id || "").toLowerCase()
			var symbolKind = part.kind || "component"
			if (part.kind === "source") title = "Source"
			else if (part.kind === "load") title = "Load"
			else if (part.kind === "line") title = "Line"
			else if (part.kind === "transformer") title = "Transformer"
			if (/(generator|synchron|syn.?gen|machine|networkinjection)/.test(identityLower) ||
				/(^|[^a-z])gen([0-9]*|erator)([^a-z]|$)/.test(identityLower)) {
				symbolKind = "generator"
				title = "Generator"
			}
			rendered.push({kind:part.kind, id:part.id, x:part.x, y:part.y,
				rotationDeg:part.rotationDeg || 0, flipHorizontal:part.flipHorizontal || false, symbolKind:symbolKind,
				name:part.name || part.title || part.id, modelType:part.modelType || "", parameters:part.parameters || {}, generic:true,
				from:part.from || "", to:part.to || "", bus:part.bus || "",
				terminalCount:part.terminalCount,
				fromBusPort:-1, toBusPort:-1, busPort:-1, title:title,
				locked:true, removable:false, rotationSupported:true})
		}
		return rendered
	}
	var config = configuration
	var blocks = []
	var isIeee9 = templateId === "ieee9-pf"
	var isHvdc = templateId === "hvdc-transmission"
	function busById(id) {
		return busesById[id] || null
	}
	function append(items, kind, key, lockedOverride, defaultTitle) {
		for (var j = 0; j < items.length; j++) {
			var item = items[j]
			var itemKind = item.kind || kind
			var generatedTitle = defaultTitle
			if (!generatedTitle) {
				if (itemKind === "line") generatedTitle = "PiLine"
				else if (itemKind === "transformer") generatedTitle = "Transformer"
				else if (itemKind === "source") generatedTitle = "Generator"
				else if (itemKind === "load") generatedTitle = "PQ Load"
				else {
					var titleKind = item.kind || itemKind
					generatedTitle = titleKind.charAt(0).toUpperCase() + titleKind.slice(1)
				}
			}
			var a = busById(item.from || item.bus)
			var b = busById(item.to)
			var defaultX = a && b ? (a.x + b.x) / 2 : (a ? Math.max(0.07, Math.min(0.93, a.x + (a.x > 0.5 ? 0.11 : -0.11))) : 0.5)
			var defaultY = a && b ? (a.y + b.y) / 2 : (a ? a.y : 0.5)
			blocks.push({kind: itemKind, id: item.id, x: item.x === undefined ? defaultX : item.x,
				y: item.y === undefined ? defaultY : item.y, from: item.from || "", to: item.to || "",
				rotationDeg: item.rotationDeg || 0, flipHorizontal:item.flipHorizontal || false, bus: item.bus || "",
				fromBusPort: item.fromBusPort === undefined ? -1 : item.fromBusPort,
				toBusPort: item.toBusPort === undefined ? -1 : item.toBusPort,
				busPort: item.busPort === undefined ? -1 : item.busPort,
				symbolKind: item.symbolKind || key || (itemKind === "source" ? "generator" : itemKind),
				title: item.name || generatedTitle,
				locked: lockedOverride === true || itemKind === "source",
				removable: lockedOverride !== true && itemKind !== "source",
				rotationSupported:true,
				editable: lockedOverride !== true && itemKind !== "source"})
		}
	}
	if (isIeee9) {
		append(config.baseComponents || [], "component", "", true)
		append(config.extraLines || [], "line")
		append(config.extraTransformers || [], "transformer")
	} else {
		var sourceBus = busById(config.sourceBus)
		if (sourceBus) blocks.push({kind:"source", symbolKind:"source", id:"source", x:Math.max(0.06,sourceBus.x-0.17), y:sourceBus.y-0.08, bus:config.sourceBus, title:"Slack source", locked:true, removable:false, rotationSupported:true})
		append(config.lines || [], "line")
		append(config.transformers || [], "transformer")
		if (!isHvdc) append(config.generators || [], "source", "generator")
		else append((config.generators || []).filter(function(generator) {
			return generator.modelKind !== "ssn-mmc"
		}), "source", "generator")
		append(config.shunts || [], "shunt")
	}
	if (isHvdc) {
		var converters = config.hvdcConverters || []
		for (var hi = 0; hi < converters.length; hi++) {
			var hvdc = converters[hi]
			var positive = "", negative = ""
			var terminals = hvdc.dcTerminals || []
			for (var ti = 0; ti < terminals.length; ti++) {
				var terminal = terminals[ti]
				if (Number(terminal.sequenceNumber) === 2) positive = terminal.bus
				else if (Number(terminal.sequenceNumber) === 3) negative = terminal.bus
			}
			var acBus = hvdc.acBus || ""
			var stationBus = busById(acBus)
			blocks.push({kind:"converter", symbolKind:"converter", id:hvdc.id,
				x:stationBus ? stationBus.x : 0.5, y:0.51,
				rotationDeg:hvdc.rotationDeg || 0, flipHorizontal:hvdc.flipHorizontal || false,
				from:acBus, to:positive, connections:[acBus, positive, negative],
				terminalCount:3, emt3:true, mmcStation:true,
				portLabels:["AC", "+", "−"], title:hvdc.name || "MMC station",
				locked:true, removable:false, rotationSupported:true})
		}
		var dcLines = config.dcLines || []
		for (var di = 0; di < dcLines.length; di++) {
			var dcLine = dcLines[di]
			var dcFrom = busById(dcLine.from), dcTo = busById(dcLine.to)
			blocks.push({kind:"dc-line", symbolKind:"line", id:dcLine.id,
				x:(dcFrom && dcTo) ? (dcFrom.x + dcTo.x) / 2 : 0.5,
				y:(dcFrom && dcTo) ? (dcFrom.y + dcTo.y) / 2 : 0.78,
				rotationDeg:dcLine.rotationDeg || 0, flipHorizontal:dcLine.flipHorizontal || false,
				from:dcLine.from, to:dcLine.to, terminalCount:2,
				domain:"DC", title:dcLine.name || "DC cable", locked:true,
				removable:false, rotationSupported:true})
		}
	}
	append(isIeee9 ? (config.extraLoads || []) : (config.loads || []), "load")
	append(config.resistors || [], "resistor", "resistor", true)
	append(config.passives || [], "component", "", true)
	append(config.currentSources || [], "source", "source", true, "Current source")
	append(config.switches || [], "switch", "switch", true, "Switch")
	var addedComponents = config.emt3Components || []
	for (var ai = 0; ai < addedComponents.length; ai++) {
		var added = addedComponents[ai], addedEnds = added.connections || []
		var oneEnd = Number(added.terminalCount) === 1
		var firstBus = addedEnds.length > 0 ? busById(addedEnds[0]) : null
		var secondBus = addedEnds.length > 1 ? busById(addedEnds[1]) : null
		blocks.push({kind:added.kind, id:added.id, x:added.x === undefined ? (firstBus && secondBus ? (firstBus.x + secondBus.x) / 2 : (firstBus ? firstBus.x : 0.5)) : added.x,
			y:added.y === undefined ? (firstBus && secondBus ? (firstBus.y + secondBus.y) / 2 : (firstBus ? firstBus.y : 0.5)) : added.y, rotationDeg:added.rotationDeg || 0,
			flipHorizontal:added.flipHorizontal || false,
			terminalCount:added.terminalCount, connections:addedEnds,
			bus:oneEnd ? (addedEnds[0] || "") : "", from:!oneEnd ? (addedEnds[0] || "") : "", to:!oneEnd ? (addedEnds[1] || "") : "",
			fromBusPort:-1, toBusPort:-1, busPort:-1, title:added.title || added.kind,
			removable:true, rotationSupported:true, editable:true, emt3:true})
	}
	var overrides = config.diagramPositions || {}
	for (var oi = 0; oi < blocks.length; oi++) {
		var saved = overrides[blocks[oi].id]
		if (!saved) continue
		if (saved.x !== undefined) blocks[oi].x = saved.x
		if (saved.y !== undefined) blocks[oi].y = saved.y
		if (saved.rotationDeg !== undefined) blocks[oi].rotationDeg = saved.rotationDeg
		if (saved.flipHorizontal !== undefined) blocks[oi].flipHorizontal = saved.flipHorizontal
	}
	return blocks
}
