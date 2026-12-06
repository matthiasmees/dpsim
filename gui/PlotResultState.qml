import QtQuick

QtObject {
	id: plotResultState
	property var controller
	property bool genericCxxExample: false
	property string resultMetric: "Active power"
	property int genericPrimaryIndex: 0
	property int genericSecondaryIndex: 2

	function resetMetricForMode() {
		resultMetric = controller.mode === "PF" ? "Active power" : "Current"
	}

	function currentSeries() {
		var result = controller.results
		if (controller.mode === "PF") {
			if (resultMetric === "Active power") return result.activePowerMw || []
			if (resultMetric === "Reactive power") return result.reactivePowerMvar || []
			return result.voltagePu || []
		}
		if (resultMetric === "Current") return result.current || []
		if (resultMetric === "Active power") return result.activePower || []
		if (resultMetric === "Reactive power") return result.reactivePower || []
		if (resultMetric === "Frequency") return result.frequency || []
		return result.voltage || []
	}

	function currentUnit() {
		if (controller.mode !== "PF") {
			if (resultMetric === "Current") return "A"
			if (resultMetric === "Active power") return "MW"
			if (resultMetric === "Reactive power") return "Mvar"
			if (resultMetric === "Frequency") return "Hz"
			return controller.mode === "EMT" ? "V" : "V rms"
		}
		if (resultMetric === "Active power") return "MW"
		if (resultMetric === "Reactive power") return "Mvar"
		return "pu"
	}

	function currentRange(values) {
		if (controller.mode === "PF" && resultMetric === "Voltage magnitude") return [0.9, 1.1]
		if (!values || values.length === 0) return [-1, 1]
		var low = Number(values[0]), high = Number(values[0])
		for (var i = 1; i < values.length; i++) {
			low = Math.min(low, Number(values[i]))
			high = Math.max(high, Number(values[i]))
		}
		var pad = (high - low) * 0.12
		if (pad === 0) pad = Math.max(Math.abs(high) * 0.1, 1)
		return [low - pad, high + pad]
	}

	function secondarySeries() {
		var result = controller.results
		if (controller.mode === "PF") {
			if (resultMetric === "Voltage angle") return result.voltageAngleDeg || []
			if (resultMetric === "Reactive power") return result.reactivePowerMvar || []
			if (resultMetric === "Load consumption") return result.loadConsumptionMw || []
			return result.activePowerMw || []
		}
		if (resultMetric === "Current") return result.current || []
		if (resultMetric === "Active power") return result.activePower || []
		if (resultMetric === "Reactive power") return result.reactivePower || []
		if (resultMetric === "Frequency") return result.frequency || []
		return result.current || []
	}

	function secondaryUnit() {
		if (controller.mode === "PF") {
			if (resultMetric === "Voltage angle") return "deg"
			return resultMetric === "Reactive power" ? "Mvar" : "MW"
		}
		if (resultMetric === "Active power") return "MW"
		if (resultMetric === "Reactive power") return "Mvar"
		if (resultMetric === "Frequency") return "Hz"
		return "A"
	}

	function genericSeriesList() { return controller.results.plotSeries || [] }
	function usesLoggedSignalPlots() { return genericCxxExample || genericSeriesList().length > 0 }
	function genericSeriesLabels() {
		var list = genericSeriesList(), labels = []
		for (var i = 0; i < list.length; i++) labels.push(list[i].name)
		return labels
	}
	function genericSeries(index) {
		var list = genericSeriesList()
		return index >= 0 && index < list.length ? list[index] : ({name:"Logged signal", unit:"", values:[], times:[]})
	}

	function chooseDefaultGenericPlots() {
		var signals = genericSeriesList(), voltage = -1, current = -1
		for (var i = 0; i < signals.length; i++) {
			if (voltage < 0 && signals[i].unit === "V") voltage = i
			if (current < 0 && signals[i].unit === "A") current = i
		}
		genericPrimaryIndex = voltage >= 0 ? voltage : 0
		genericSecondaryIndex = current >= 0
			? current : Math.min(1, Math.max(0, signals.length - 1))
	}

	function selectGenericSeriesForComponent(componentId) {
		if (!componentId) return false
		var series = genericSeriesList()
		for (var i = 0; i < series.length; ++i) {
			if ((series[i].name || "").indexOf(componentId) >= 0) {
				genericPrimaryIndex = i
				return true
			}
		}
		return false
	}
}
