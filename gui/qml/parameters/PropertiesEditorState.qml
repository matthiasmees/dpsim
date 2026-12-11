import QtQuick
import "EngineeringUnits.js" as EngineeringUnits
import "ParameterTableModel.js" as ParameterTableModel

QtObject {
	id: root
	property var controller
	property var networkConfiguration
	property string selectedComponentId: ""
	property string selectedComponentKind: ""
	property bool genericCxxExample: false
	readonly property var generatorSetpointKinds: [
		"synchronous-generator-ideal", "synchronous-generator-3vbr",
		"synchronous-generator-4pcm", "synchronous-generator-4vbr",
		"synchronous-generator-5vbr", "synchronous-generator-6avbr",
		"synchronous-generator-6bvbr", "synchronous-generator-vbr",
		"synchronous-generator-dq-ode", "synchronous-generator-dq-trapezoidal",
		"ssn-gfm", "ssn-synchronous-generator", "ssn-synchronous-generator-full-order",
		"synchronous-generator-transient-stability", "vsi-voltage-control-vco"]

	function selectedComponentSupportsSetpoints() {
		return generatorSetpointKinds.indexOf(selectedComponentKind) >= 0
	}

	function selectedComponentData() {
		if (!selectedComponentId) return null
		var config = networkConfiguration
		if (controller.templateId === "cim-import" && selectedComponentId === "source") {
			return {
				id: "source",
				name: config.sourceName || "Network injection",
				bus: config.sourceBus || "",
				sourceVoltageKv: config.sourceVoltageKv === undefined ? 20 : config.sourceVoltageKv,
				sourceResistanceOhm: config.sourceResistanceOhm === undefined ? 0.001 : config.sourceResistanceOhm
			}
		}
		if (genericCxxExample) {
			var imported = config.genericTopology || {}, importedComponents = imported.components || []
			for (var ci = 0; ci < importedComponents.length; ci++)
				if (importedComponents[ci].id === selectedComponentId) return importedComponents[ci].parameters || {}
			return null
		}
		var native = config.emt3Components || []
		for (var ni = 0; ni < native.length; ni++)
			if (native[ni].id === selectedComponentId) return native[ni].parameters || {}
		var keys = ["baseComponents", "loads", "extraLoads", "generators", "transformers", "extraTransformers", "lines", "extraLines", "shunts"]
		for (var k = 0; k < keys.length; k++) {
			var items = config[keys[k]] || []
			for (var i = 0; i < items.length; i++) if (items[i].id === selectedComponentId) {
				if (controller.templateId === "hvdc-transmission" && items[i].modelKind === "ssn-mmc") {
					var converter = (config.hvdcConverters || []).find(function(candidate) { return candidate.id === selectedComponentId }) || {}
					var controls = converter.controls || {}
					var selected = Object.assign({}, items[i])
					if (controls.pPccControl === "udc") selected.dcVoltageSetpointV = controls.targetUdcV
					return selected
				}
				return items[i]
			}
		}
		return null
	}

	function selectedParameterRows() {
		var item = selectedComponentData(), rows = []
		if (!item) return rows
		if (genericCxxExample) {
			var imported = networkConfiguration.genericTopology || {}
			for (var ci = 0; ci < (imported.components || []).length; ci++) {
				var component = imported.components[ci]
				if (component.id !== selectedComponentId) continue
				rows.push({label:"Model type", value:component.modelType || component.kind, displayValue:component.modelType || component.kind, key:"modelType", editable:false})
				var values = component.parameters || {}
				for (var parameter in values) rows.push({label:ParameterTableModel.parameterValueLabel(parameter), value:String(values[parameter]), displayValue:String(values[parameter]), key:parameter, editable:false})
				return rows
			}
			return rows
		}
		var nativeComponents = networkConfiguration.emt3Components || [], isNative = false
		for (var ni = 0; ni < nativeComponents.length; ni++)
			if (nativeComponents[ni].id === selectedComponentId) { isNative = true; break }
		for (var key in item) {
			if (key === "modelParameters" || key === "controls") continue
			if (key === "x" || key === "y" || (key === "name" && isNative) || key === "fromBusPort" || key === "toBusPort" || key === "busPort") continue
			var label = ParameterTableModel.parameterValueLabel(key)
			if (selectedComponentKind === "source" && key === "activePowerKw" && item.busType === "Slack")
				label = "Initial active power · kW (slack output is calculated)"
			var unitView = EngineeringUnits.parameterView(key, Number(item[key]), label)
			if (unitView) label = unitView.label
			rows.push({label:label, value:String(item[key]), displayValue:unitView ? unitView.value : String(item[key]),
				displayFactor:unitView ? unitView.factor : 1, key:key,
				editable:controller.isComponentParameterEditable(selectedComponentId, key),
				booleanValue:isNative && typeof item[key] === "boolean"})
		}
		if (selectedComponentKind === "converter") {
			var modelParameters = item.modelParameters || {}
			for (var modelKey in modelParameters) {
				if (typeof modelParameters[modelKey] !== "number") continue
				rows.push({label:ParameterTableModel.parameterValueLabel(modelKey), value:String(modelParameters[modelKey]), displayValue:String(modelParameters[modelKey]), key:modelKey, editable:false})
			}
		}
		return rows
	}

	function selectedComponentTitle() {
		if (!selectedComponentId) return ""
		var components = networkConfiguration.emt3Components || []
		for (var i = 0; i < components.length; i++)
			if (components[i].id === selectedComponentId) return components[i].title || components[i].kind
		return ""
	}

	function selectedComponentValue(key, fallback) {
		var item = selectedComponentData()
		return item && item[key] !== undefined ? item[key] : fallback
	}
}
