import QtQuick

QtObject {
	property var hostWindow
	property var controller

	function eventSupportAvailable() {
		return ["emt3-canvas", "ieee9-pf", "ieee39", "ieee118", "cim-import", "slack-piline-load"].includes(controller.templateId)
	}

	function eventTargets(type) {
		var list = [], seen = {}, config = hostWindow.networkConfiguration, buses = {}
		var busList = config.buses || []
		for (var bi = 0; bi < busList.length; bi++) buses[busList[bi].id] = true
		function add(component, kind, category) {
			var id = component.id || ""
			var connections = component.connections || []
			var isSwitch = kind === "switch" || kind === "series-switch"
			var isLoad = kind === "load" || kind === "pq-load" || kind === "rx-load"
			var isSetpointInverter = ["vsi-average-dq", "ssn-gfm"].includes(kind) && controller.mode === "EMT"
			var generatorEventWorkflow = ["emt3-canvas", "ieee39", "ieee118", "cim-import"].includes(controller.templateId)
			var isSetpointGenerator = generatorEventWorkflow && controller.supportsMechanicalPowerEvent(kind)
			var bus = component.bus || component.busId || (connections[0] || "")
			var allowed = type === "switch" ? isSwitch : (type === "load-step" ? isLoad : (isLoad || isSetpointInverter || isSetpointGenerator))
			var toBus = component.to || component.toBus || (connections[1] || "")
			if (!id || seen[id] || !allowed || (busList.length && ((isLoad || isSwitch || isSetpointInverter || isSetpointGenerator) && !bus)) || (busList.length && bus && !buses[bus]) || (type === "switch" && busList.length && (!toBus || !buses[toBus]))) return
			seen[id] = true
			list.push({id:id, kind:isSwitch ? "switch" : (isSetpointGenerator ? "generator" : (isSetpointInverter ? "inverter" : "load")), parameter:"activePowerW", name:(component.name || component.title || id) + (bus ? " · " + bus : "")})
		}
		var base = config.baseComponents || []
		for (var b = 0; b < base.length; b++) add(base[b], base[b].kind)
		var loads = config.loads || []
		if (controller.templateId === "ieee9-pf") loads = loads.concat(config.extraLoads || [])
		for (var l = 0; l < loads.length; l++) add(loads[l], "load")
		var switches = config.switches || []
		for (var s = 0; s < switches.length; s++) add(switches[s], "switch")
		if (type === "setpoint" && ["DP", "EMT"].includes(controller.mode) && ["emt3-canvas", "ieee39", "ieee118", "cim-import"].includes(controller.templateId)) {
			var generators = config.generators || []
			for (var g = 0; g < generators.length; g++) {
				var kind = generators[g].modelKind || "synchronous-generator-ideal"
				if (kind === "ssn-gfm") {
					if (controller.mode === "EMT") add(generators[g], kind)
				} else if (controller.supportsMechanicalPowerEvent(kind)) {
					add(generators[g], kind)
				}
			}
		}
		var components = config.emt3Components || []
		for (var i = 0; i < components.length; i++) add(components[i], components[i].kind)
		return list
	}
	function eventParameters(type, targetId) {
		var targets = eventTargets(type)
		for (var i = 0; i < targets.length; i++) {
			if (targets[i].id !== targetId) continue
			if (targets[i].kind === "generator") return [{key:"activePowerW", label:"Final mechanical power after event"}]
			if (targets[i].kind === "inverter") return [{key:"activePowerW", label:"Final active power after event"},{key:"reactivePowerVar", label:"Final reactive power after event"}]
		}
		return [{key:"activePowerW",label:"Final active power after step"},{key:"reactivePowerVar",label:"Final reactive power after step"}]
	}
	function eventValueLabel(type, targetId, parameter) {
		var options = eventParameters(type, targetId)
		for (var i = 0; i < options.length; i++)
			if (options[i].key === parameter) return options[i].label
		if (parameter === "voltageV") return "Final voltage setpoint after event"
		return parameter === "reactivePowerVar" ? "Final reactive power after event" : "Final active power after event"
	}
	function eventUnits(parameter) {
		if (parameter === "reactivePowerVar") return [{key:"var",label:"var"},{key:"kvar",label:"kvar"},{key:"Mvar",label:"Mvar"}]
		if (parameter === "voltageV") return [{key:"V",label:"V"}]
		return [{key:"W",label:"W"},{key:"kW",label:"kW"},{key:"MW",label:"MW"}]
	}
	function eventUnitFactor(unit) {
		return ({W:1,kW:1e3,MW:1e6,var:1,kvar:1e3,Mvar:1e6,V:1})[String(unit)] || 1
	}
	function eventDisplayUnit(parameter, value, storedUnit) {
		var units = eventUnits(parameter)
		for (var i = 0; i < units.length; i++)
			if (units[i].key === storedUnit) return storedUnit
		var magnitude = Math.abs(Number(value))
		var base = parameter === "reactivePowerVar" ? ["var","kvar","Mvar"] : ["W","kW","MW"]
		return magnitude >= 1e6 ? base[2] : (magnitude >= 1e3 ? base[1] : base[0])
	}
	function eventValueDisplay(type, targetId, parameter, value, storedUnit) {
		var unit = eventDisplayUnit(parameter, value, storedUnit)
		var factor = eventUnitFactor(unit)
		var shown = Number(value) / factor
		return {unit:unit, factor:factor, value:Number(shown.toPrecision(6)).toString(),
			label:eventValueLabel(type, targetId, parameter) + " · " + unit}
	}
}
