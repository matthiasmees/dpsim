import QtQuick

QtObject {
	id: root
	property var hostWindow
	property var controller
	readonly property var generatorSetpointKinds: [
		"synchronous-generator-ideal", "synchronous-generator-3vbr",
		"synchronous-generator-4pcm", "synchronous-generator-4vbr",
		"synchronous-generator-5vbr", "synchronous-generator-6avbr",
		"synchronous-generator-6bvbr", "synchronous-generator-vbr",
		"synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal",
		"ssn-gfm", "ssn-synchronous-generator",
		"synchronous-generator-transient-stability", "vsi-voltage-control-vco"]

	function selectedComponentSupportsSetpoints() {
		return generatorSetpointKinds.indexOf(hostWindow.selectedComponentKind) >= 0
	}

	function selectedComponentData() {
		if (!hostWindow.selectedComponentId) return null
		var config = hostWindow.networkConfiguration
		if (hostWindow.isGenericCxxExample()) {
			var imported = config.genericTopology || {}, importedComponents = imported.components || []
			for (var ci = 0; ci < importedComponents.length; ci++)
				if (importedComponents[ci].id === hostWindow.selectedComponentId) return importedComponents[ci].parameters || {}
			return null
		}
		var native = config.emt3Components || []
		for (var ni = 0; ni < native.length; ni++)
			if (native[ni].id === hostWindow.selectedComponentId) return native[ni].parameters || {}
		var keys = ["baseComponents", "loads", "extraLoads", "generators", "transformers", "extraTransformers", "lines", "extraLines"]
		for (var k = 0; k < keys.length; k++) {
			var items = config[keys[k]] || []
			for (var i = 0; i < items.length; i++) if (items[i].id === hostWindow.selectedComponentId) return items[i]
		}
		return null
	}

	function selectedParameterRows() {
		var item = selectedComponentData(), rows = []
		if (!item) return rows
		if (hostWindow.isGenericCxxExample()) {
			var imported = hostWindow.networkConfiguration.genericTopology || {}
			for (var ci = 0; ci < (imported.components || []).length; ci++) {
				var component = imported.components[ci]
				if (component.id !== hostWindow.selectedComponentId) continue
				rows.push({label:"Model type", value:component.modelType || component.kind, displayValue:component.modelType || component.kind, key:"modelType", editable:false})
				var values = component.parameters || {}
				for (var parameter in values) rows.push({label:hostWindow.parameterValueLabel(parameter), value:String(values[parameter]), displayValue:String(values[parameter]), key:parameter, editable:false})
				return rows
			}
			return rows
		}
		var nativeComponents = hostWindow.networkConfiguration.emt3Components || [], isNative = false
		for (var ni = 0; ni < nativeComponents.length; ni++)
			if (nativeComponents[ni].id === hostWindow.selectedComponentId) { isNative = true; break }
		var labels = {id:"Component ID", bus:"Connected bus", from:"From bus", to:"To bus",
			activePowerKw:"Active power · kW", reactivePowerKvar:"Reactive power · kvar",
			activePowerMw:"Active power · MW", reactivePowerMvar:"Reactive power · Mvar",
			voltageV:"Voltage setpoint · V", ratedPowerKVA:"Rated power · kVA",
			nominalVoltagePrimaryV:"Primary voltage · V", nominalVoltageSecondaryV:"Secondary voltage · V",
			ratedPowerVA:"Rated power · VA", resistanceOhm:"Resistance · Ω", inductanceH:"Inductance · H",
			capacitanceF:"Capacitance · F", ratioAbs:"Turns ratio", phaseShiftRad:"Phase shift · rad",
			noLoadCurrentPu:"No-load current · pu", noLoadLossPu:"No-load loss · pu"}
		for (var key in item) {
			if (key === "x" || key === "y" || (key === "name" && isNative) || key === "fromBusPort" || key === "toBusPort" || key === "busPort") continue
			var label = labels[key] || key.replace(/([A-Z])/g, " $1").replace(/^./, function(c) { return c.toUpperCase() })
			var generatorSetpoint = hostWindow.selectedComponentKind === "source" &&
				["voltageV", "ratedPowerKVA"].includes(key)
			if (hostWindow.selectedComponentKind === "source" && key === "activePowerKw" && item.busType !== "Slack")
				generatorSetpoint = true
			if (hostWindow.selectedComponentKind === "source" && key === "activePowerKw" && item.busType === "Slack")
				label = "Initial active power · kW (slack output is calculated)"
			var unitView = hostWindow.engineeringParameterView(key, Number(item[key]), label)
			if (unitView) label = unitView.label
			var benchmarkEditable = false
			if (!isNative) {
				var isIeee9BaseComponent = controller.templateId === "ieee9-pf" && String(item.id || "").indexOf("base") === 0
				if (hostWindow.selectedComponentKind === "load")
					benchmarkEditable = ["activePowerMw", "reactivePowerMvar", "activePowerKw", "reactivePowerKvar"].includes(key)
				else if (hostWindow.selectedComponentKind === "line")
					benchmarkEditable = ["resistanceOhm", "inductanceH", "capacitanceF"].includes(key) || (isIeee9BaseComponent && key === "conductanceS")
				else if (hostWindow.selectedComponentKind === "transformer" && controller.templateId === "cim-import")
					benchmarkEditable = ["resistanceOhm", "inductanceH", "ratioAbs", "ratedPowerVA", "noLoadCurrentPu", "noLoadLossPu"].includes(key)
				else if (hostWindow.selectedComponentKind === "transformer" && controller.templateId === "ieee9-pf")
					benchmarkEditable = ["resistanceOhm", "inductanceH"].includes(key) || (isIeee9BaseComponent && ["nominalVoltagePrimaryV", "nominalVoltageSecondaryV", "ratioAbs"].includes(key))
			}
			rows.push({label:label, value:String(item[key]), displayValue:unitView ? unitView.value : String(item[key]),
				displayFactor:unitView ? unitView.factor : 1, key:key,
				editable:generatorSetpoint || benchmarkEditable || (isNative && typeof item[key] === "number"),
				booleanValue:isNative && typeof item[key] === "boolean"})
		}
		return rows
	}

	function selectedComponentTitle() {
		if (!hostWindow.selectedComponentId) return ""
		var components = hostWindow.networkConfiguration.emt3Components || []
		for (var i = 0; i < components.length; i++)
			if (components[i].id === hostWindow.selectedComponentId) return components[i].title || components[i].kind
		return ""
	}

	function selectedComponentValue(key, fallback) {
		var item = selectedComponentData()
		return item && item[key] !== undefined ? item[key] : fallback
	}
}
