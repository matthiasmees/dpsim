import QtQuick

QtObject {
	property var controller
	readonly property var networkConfiguration: controller ? controller.configuration : ({})
	property var pendingEventTimes: ({})

	function eventSupportAvailable() {
		return controller.canvasEventsSupported()
	}
	function addEvent(type) {
		return controller.addCanvasEvent(type)
	}
	function removeEvent(index) {
		clearPendingEventTime(index)
		controller.removeCanvasEvent(index)
	}
	function setPendingEventTime(index, value) {
		var pending = Object.assign({}, pendingEventTimes)
		pending[String(index)] = String(value)
		pendingEventTimes = pending
	}
	function clearPendingEventTime(index) {
		var pending = Object.assign({}, pendingEventTimes)
		delete pending[String(index)]
		pendingEventTimes = pending
	}
	function parseNumericInput(value) {
		var text = String(value).trim()
		if (!text) return NaN
		var comma = text.lastIndexOf(",")
		var dot = text.lastIndexOf(".")
		if (comma >= 0 && dot >= 0) {
			if (comma > dot)
				text = text.replace(/\./g, "").replace(",", ".")
			else
				text = text.replace(/,/g, "")
		} else if (comma >= 0) {
			if (text.indexOf(",") !== comma) return NaN
			text = text.replace(",", ".")
		}
		return Number(text)
	}
	function commitPendingEventTime(index) {
		var key = String(index)
		if (pendingEventTimes[key] === undefined) return true
		var requested = parseNumericInput(pendingEventTimes[key])
		var duration = Number(networkConfiguration.simulationTimeSeconds || 0)
		if (!isFinite(requested) || requested <= 0 || duration <= 0 || requested >= duration)
			return false
		var draft = pendingEventTimes[key]
		clearPendingEventTime(index)
		if (controller.updateCanvasEvent(index, "timeSeconds", requested)) return true
		setPendingEventTime(index, draft)
		return false
	}
	function flushPendingEventTimes() {
		var keys = Object.keys(pendingEventTimes)
		for (var i = 0; i < keys.length; i++) {
			var index = Number(keys[i])
			if (!commitPendingEventTime(index)) clearPendingEventTime(index)
		}
	}
	function applyEventValue(index, key, value) {
		if (key !== "timeSeconds" && !commitPendingEventTime(index)) return false
		var applied = controller.updateCanvasEvent(index, key, value)
		if (key === "timeSeconds" && applied) clearPendingEventTime(index)
		return applied
	}
	function eventValue(index, key) {
		var events = networkConfiguration.events || []
		return index >= 0 && index < events.length ? events[index][key] : undefined
	}
	function eventPreValue(index) {
		var events = networkConfiguration.events || []
		if (index < 0 || index >= events.length) return undefined
		var event = events[index]
		var targets = eventTargets(event.type)
		for (var i = 0; i < targets.length; i++) {
			if (targets[i].id === event.target)
				return Number(targets[i][event.parameter])
		}
		return Number(event.value)
	}

	function eventTargets(type) {
		return controller.canvasEventTargets(type)
	}
	function eventParameters(type, targetId) {
		var targets = eventTargets(type)
		for (var i = 0; i < targets.length; i++) {
			if (targets[i].id !== targetId) continue
			if ((controller.mode === "EMT-DC" || controller.mode === "DP-DC") &&
				targets[i].kind === "load")
				return [{key:"activePowerW",label:"Final DC active power after step"}]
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
	function eventPreValueDisplay(index) {
		var events = networkConfiguration.events || []
		if (index < 0 || index >= events.length) return null
		var event = events[index]
		return eventValueDisplay(event.type, event.target, event.parameter,
			eventPreValue(index), event.displayUnit || "")
	}
}
