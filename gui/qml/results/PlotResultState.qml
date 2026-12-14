import QtQuick

QtObject {
	id: plotResultState
	property var controller
	property bool genericCxxExample: false
	property string resultMetric: "Active power"
	property int genericPrimaryIndex: 0
	property int genericSecondaryIndex: 2
	function resultMode() {
		var result = controller.results || ({})
		return String(result.mode || controller.mode)
	}

	function resetMetricForMode() {
		resultMetric = resultMode() === "PF" ? "Active power"
			: (resultMode() === "SP" ? "Voltage magnitude (V)" : "Current")
	}

	function currentSeries() {
		var result = controller.results
		if (resultMode() === "PF" || resultMode() === "SP") {
			if (resultMetric === "Active power") return result.activePowerMw || []
			if (resultMetric === "Reactive power") return result.reactivePowerMvar || []
			if (resultMode() === "SP" && resultMetric === "Voltage magnitude (V)") return result.voltageV || []
			return result.voltagePu || []
		}
		if (resultMetric === "Current") return result.current || []
		if (resultMetric === "Active power") return result.activePower || []
		if (resultMetric === "Reactive power") return result.reactivePower || []
		if (resultMetric === "Frequency") return result.frequency || []
		return result.voltage || []
	}

	function currentUnit() {
		if (resultMode() !== "PF" && resultMode() !== "SP") {
			if (resultMetric === "Current") return "A"
			if (resultMetric === "Active power") return "MW"
			if (resultMetric === "Reactive power") return "Mvar"
			if (resultMetric === "Frequency") return "Hz"
			return resultMode() === "EMT" || resultMode() === "EMT-DC" || resultMode() === "DP-DC" ? "V" : "V rms"
		}
		if (resultMode() === "SP" && resultMetric === "Voltage magnitude (V)") return "V"
		if (resultMetric === "Active power") return "MW"
		if (resultMetric === "Reactive power") return "Mvar"
		return "pu"
	}

	function currentRange(values) {
		if ((resultMode() === "PF" || resultMode() === "SP") && resultMetric === "Voltage magnitude") return [0.9, 1.1]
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
		if (resultMode() === "PF" || resultMode() === "SP") {
			if (resultMode() === "SP" && resultMetric === "Voltage magnitude (V)") return result.voltageV || []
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
		if (resultMode() === "PF" || resultMode() === "SP") {
			if (resultMode() === "SP" && resultMetric === "Voltage magnitude (V)") return "V"
			if (resultMetric === "Voltage angle") return "deg"
			return resultMetric === "Reactive power" ? "Mvar" : "MW"
		}
		if (resultMetric === "Active power") return "MW"
		if (resultMetric === "Reactive power") return "Mvar"
		if (resultMetric === "Frequency") return "Hz"
		return "A"
	}

	function genericSeriesList() {
		var source = controller.results.plotSeries || []
		if (resultMode() !== "DP") return source
		var magnitudes = []
		for (var i = 0; i < source.length; i++)
			if (!/\bphase\s*[abc]\b/i.test(String(source[i].name || "")))
				magnitudes.push(source[i])
		return magnitudes
	}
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
			var name = String(signals[i].name || "")
			if (voltage < 0 && name.indexOf("Voltage RMS ·") === 0) voltage = i
			if (current < 0 && name.indexOf("Current RMS ·") === 0) current = i
		}
		for (var j = 0; j < signals.length; j++) {
			if (voltage < 0 && signals[j].unit === "V") voltage = j
			if (current < 0 && signals[j].unit === "A") current = j
		}
		genericPrimaryIndex = voltage >= 0 ? voltage : 0
		genericSecondaryIndex = current >= 0
			? current : Math.min(1, Math.max(0, signals.length - 1))
	}

	function selectGenericSeriesForComponent(componentId) {
		if (!componentId) return false
		var series = genericSeriesList()
		// Prefer the cycle-RMS representation for a component when it is
		// available. The raw instantaneous current remains selectable from the
		// signal picker.
		for (var i = 0; i < series.length; ++i) {
			var name = String(series[i].name || "")
			if (name.indexOf("Current RMS ·") === 0 && name.indexOf(componentId) >= 0) {
				genericPrimaryIndex = i
				return true
			}
		}
		for (var j = 0; j < series.length; ++j) {
			if ((series[j].name || "").indexOf(componentId) >= 0) {
				genericPrimaryIndex = j
				return true
			}
		}
		return false
	}
}
