import QtQuick

QtObject {
	property var hostWindow
	property var controller

	function currentSeries() {
		var result = controller.results
		if (controller.mode === "PF") {
			if (hostWindow.resultMetric === "Active power") return result.activePowerMw || []
			if (hostWindow.resultMetric === "Reactive power") return result.reactivePowerMvar || []
			return result.voltagePu || []
		}
		if (hostWindow.resultMetric === "Current") return result.current || []
		if (hostWindow.resultMetric === "Active power") return result.activePower || []
		if (hostWindow.resultMetric === "Reactive power") return result.reactivePower || []
		if (hostWindow.resultMetric === "Frequency") return result.frequency || []
		return result.voltage || []
	}

	function currentUnit() {
		if (controller.mode !== "PF") {
			if (hostWindow.resultMetric === "Current") return "A"
			if (hostWindow.resultMetric === "Active power") return "MW"
			if (hostWindow.resultMetric === "Reactive power") return "Mvar"
			if (hostWindow.resultMetric === "Frequency") return "Hz"
			return controller.mode === "EMT" ? "V" : "V rms"
		}
		if (hostWindow.resultMetric === "Active power") return "MW"
		if (hostWindow.resultMetric === "Reactive power") return "Mvar"
		return "pu"
	}

	function currentRange(values) {
		if (controller.mode === "PF" && hostWindow.resultMetric === "Voltage magnitude") return [0.9, 1.1]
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
			if (hostWindow.resultMetric === "Voltage angle") return result.voltageAngleDeg || []
			if (hostWindow.resultMetric === "Reactive power") return result.reactivePowerMvar || []
			if (hostWindow.resultMetric === "Load consumption") return result.loadConsumptionMw || []
			return result.activePowerMw || []
		}
		if (hostWindow.resultMetric === "Current") return result.current || []
		if (hostWindow.resultMetric === "Active power") return result.activePower || []
		if (hostWindow.resultMetric === "Reactive power") return result.reactivePower || []
		if (hostWindow.resultMetric === "Frequency") return result.frequency || []
		return result.current || []
	}

	function secondaryUnit() {
		if (controller.mode === "PF") {
			if (hostWindow.resultMetric === "Voltage angle") return "deg"
			return hostWindow.resultMetric === "Reactive power" ? "Mvar" : "MW"
		}
		if (hostWindow.resultMetric === "Active power") return "MW"
		if (hostWindow.resultMetric === "Reactive power") return "Mvar"
		if (hostWindow.resultMetric === "Frequency") return "Hz"
		return "A"
	}

	function genericSeriesList() { return controller.results.plotSeries || [] }
	function usesLoggedSignalPlots() { return hostWindow.isGenericCxxExample() || genericSeriesList().length > 0 }
	function genericSeriesLabels() {
		var list = genericSeriesList(), labels = []
		for (var i = 0; i < list.length; i++) labels.push(list[i].name)
		return labels
	}
	function genericSeries(index) {
		var list = genericSeriesList()
		return index >= 0 && index < list.length ? list[index] : ({name:"Logged signal", unit:"", values:[], times:[]})
	}
}
