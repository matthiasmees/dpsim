import QtQuick

QtObject {
	property var controller
	readonly property var networkConfiguration: controller ? controller.configuration : ({})

	function eventSupportAvailable() {
		return controller.canvasEventsSupported()
	}
	function addEvent(type) {
		return controller.addCanvasEvent(type)
	}
	function removeEvent(index) {
		controller.removeCanvasEvent(index)
	}
	function applyEventValue(index, key, value) {
		controller.updateCanvasEvent(index, key, value)
		var events = networkConfiguration.events || []
		if (index < 0 || index >= events.length || events[index][key] === undefined) return false
		var current = events[index][key]
		if (typeof current === "number" || typeof value === "number")
			return Number(current) === Number(value)
		return current === value
	}
	function eventValue(index, key) {
		var events = networkConfiguration.events || []
		return index >= 0 && index < events.length ? events[index][key] : undefined
	}

	function eventTargets(type) {
		return controller.canvasEventTargets(type)
	}
	function eventParameters(type, targetId) {
		var targets = eventTargets(type)
		for (var i = 0; i < targets.length; i++) {
			if (targets[i].id !== targetId) continue
			if (targets[i].kind === "source") return [{key:"voltageV", label:"Final voltage setpoint after event"}]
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
