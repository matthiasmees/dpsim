import QtQuick

Rectangle {
	id: card
	property string title: "Voltage"
	property string unit: "V"
	property var values: []
	property var times: []
	property bool busProfile: false
	property bool barProfile: false
	property color plotColor: "#087e70"
	property color textColor: "#687687"
	property color gridColor: "#dce3e9"
	property color backgroundColor: "#f8fafc"
	property string mode: "PF"
	property string emptyMessage: "Run a case to calculate results"
	radius: 7
	color: backgroundColor
	border.color: gridColor

	Canvas {
		id: plot
		anchors.fill: parent
		anchors.margins: 12
		onPaint: {
			var c = getContext("2d"); c.reset()
			var w = width, h = height, left = 58, right = w - 8, top = 16, bottom = h - 28
			c.font = "10px sans-serif"; c.fillStyle = card.textColor
			c.fillText(card.title + " (" + card.unit + ")", left, 10)
			var series = card.values || []
			if (series.length === 0) {
				c.font = "11px sans-serif"; c.fillText(card.emptyMessage, left + 8, h * 0.56)
				return
			}
			var low = Number(series[0]), high = low
			for (var i = 1; i < series.length; i++) { low = Math.min(low, Number(series[i])); high = Math.max(high, Number(series[i])) }
			var plotTimes = card.times || []
			var useTimeScale = plotTimes.length === series.length && plotTimes.length > 1 && Number(plotTimes[plotTimes.length - 1]) > Number(plotTimes[0])
			var timeStart = useTimeScale ? Number(plotTimes[0]) : 0
			var timeSpan = useTimeScale ? Number(plotTimes[plotTimes.length - 1]) - timeStart : 0
			if (card.barProfile) {
				var extent = Math.max(Math.abs(low), Math.abs(high), 1e-9) * 1.12
				low = -extent; high = extent
			} else if (high === low) { var pad = Math.max(Math.abs(high) * 0.08, 1); low -= pad; high += pad }
			else { var margin = (high - low) * 0.12; low -= margin; high += margin }
			c.strokeStyle = card.gridColor; c.lineWidth = 1
			for (var tick = 0; tick < 3; tick++) {
				var y = top + (bottom - top) * tick / 2
				var label = high - (high - low) * tick / 2
				c.beginPath(); c.moveTo(left, y); c.lineTo(right, y); c.stroke()
				c.fillStyle = card.textColor
				c.fillText(label.toPrecision(3), 1, y + 3)
			}
			if (card.barProfile) {
				var zeroY = bottom - (0 - low) * (bottom - top) / (high - low)
				c.strokeStyle = card.textColor; c.lineWidth = 1.5
				c.beginPath(); c.moveTo(left, zeroY); c.lineTo(right, zeroY); c.stroke()
				var slot = (right - left) / series.length, barW = Math.max(2, slot * 0.66)
				for (var b = 0; b < series.length; b++) {
					var value = Number(series[b]), xBar = left + slot * b + (slot - barW) / 2
					var valueY = bottom - (value - low) * (bottom - top) / (high - low)
					c.fillStyle = value < 0 ? "#d95656" : "#28a86b"
					c.fillRect(xBar, Math.min(zeroY, valueY), barW, Math.max(1, Math.abs(zeroY - valueY)))
				}
			} else {
				c.strokeStyle = card.plotColor; c.lineWidth = 2; c.beginPath()
				for (var n = 0; n < series.length; n++) {
					var x = useTimeScale ? left + (right - left) * (Number(plotTimes[n]) - timeStart) / timeSpan : left + (right - left) * n / Math.max(1, series.length - 1)
					var py = bottom - (Number(series[n]) - low) * (bottom - top) / (high - low)
					if (n === 0) c.moveTo(x, py); else c.lineTo(x, py)
				}
				c.stroke()
			}
			c.fillStyle = card.textColor; c.font = "9px sans-serif"
			if (card.busProfile) {
				c.fillText("Bus 1", left, h - 5); c.fillText("Bus " + series.length, right - 28, h - 5)
			} else if (plotTimes.length > 0) {
				c.fillText(Number(plotTimes[0]).toFixed(3) + " s", left, h - 5)
				c.fillText(Number(plotTimes[plotTimes.length - 1]).toFixed(3) + " s", right - 42, h - 5)
			}
		}
		Component.onCompleted: requestPaint()
	}
	Connections {
		target: guiController
		function onResultsChanged() { plot.requestPaint() }
		function onModeChanged() { plot.requestPaint() }
	}
	Connections {
		target: card
		function onValuesChanged() { plot.requestPaint() }
		function onTimesChanged() { plot.requestPaint() }
		function onTitleChanged() { plot.requestPaint() }
		function onUnitChanged() { plot.requestPaint() }
		function onEmptyMessageChanged() { plot.requestPaint() }
		function onBusProfileChanged() { plot.requestPaint() }
		function onBarProfileChanged() { plot.requestPaint() }
		function onPlotColorChanged() { plot.requestPaint() }
		function onGridColorChanged() { plot.requestPaint() }
		function onTextColorChanged() { plot.requestPaint() }
	}
}
