import QtQuick
import "EngineeringUnits.js" as EngineeringUnits

Rectangle {
	id: card
	property string title: "Voltage"
	property string unit: "V"
	property var values: []
	property var times: []
	property var labels: []
	property var overlays: []
	property bool busProfile: false
	property bool barProfile: false
	property color plotColor: "#087e70"
	property color textColor: "#687687"
	property color gridColor: "#dce3e9"
	property color backgroundColor: "#f8fafc"
	property color tooltipBackgroundColor: "#ffffff"
	property string mode: "PF"
	property string emptyMessage: "Run a case to calculate results"
	property real hoverX: -1
	property real hoverY: -1
	property real xViewStart: 0
	property real xViewEnd: 1
	property real yViewStart: 0
	property real yViewEnd: 1
	property var cachedUnitScale: ({factor: 1, unit: ""})
	property real cachedRangeLow: Infinity
	property real cachedRangeHigh: -Infinity
	property var primaryEnvelope: []
	property var overlayEnvelopes: []
	property int renderCacheColumns: 0
	property int renderCacheGeneration: 0
	property point zoomStart: Qt.point(-1, -1)
	property point zoomCurrent: Qt.point(-1, -1)
	property point panTranslation: Qt.point(0, 0)
	property bool selectingZoom: false
	function rebuildRenderCache() {
		var samples = values || [], overlayList = overlays || []
		var canvasWidth = plot ? plot.width : Math.max(1, width - 20)
		var left = Math.min(62, Math.max(48, canvasWidth * 0.16))
		var right = Math.max(left + 20, canvasWidth - 10)
		var columns = Math.max(1, Math.floor(right - left))
		var unitScale = EngineeringUnits.plotScale(samples, unit, overlayList)
		var low = Infinity, high = -Infinity
		function scan(valuesToScan) {
			for (var i = 0; i < valuesToScan.length; i++) {
				var value = Number(valuesToScan[i]) * unitScale.factor
				if (!isFinite(value)) continue
				low = Math.min(low, value); high = Math.max(high, value)
			}
		}
		scan(samples)
		var newOverlayEnvelopes = []
		for (var overlayIndex = 0; overlayIndex < overlayList.length; overlayIndex++) {
			var overlayValues = overlayList[overlayIndex].values || []
			scan(overlayValues)
			newOverlayEnvelopes.push(buildEnvelope(overlayValues, columns))
		}
		cachedUnitScale = unitScale
		cachedRangeLow = low
		cachedRangeHigh = high
		primaryEnvelope = buildEnvelope(samples, columns)
		overlayEnvelopes = newOverlayEnvelopes
		renderCacheColumns = columns
		renderCacheGeneration++
	}
	function buildEnvelope(samples, columns) {
		var count = samples.length
		if (count <= columns * 2) return []
		var first = Math.max(0, Math.min(count - 1, Math.floor(xViewStart * (count - 1))))
		var last = Math.max(first, Math.min(count - 1, Math.ceil(xViewEnd * (count - 1))))
		var visibleCount = last - first + 1
		var bucketCount = Math.max(1, Math.min(columns, visibleCount))
		var envelope = []
		for (var bucket = 0; bucket < bucketCount; bucket++) {
			var start = first + Math.floor(bucket * visibleCount / bucketCount)
			var end = Math.max(start + 1, first + Math.floor((bucket + 1) * visibleCount / bucketCount))
			var minIndex = -1, maxIndex = -1, minValue = Infinity, maxValue = -Infinity
			for (var index = start; index < Math.min(last + 1, end); index++) {
				var value = Number(samples[index])
				if (!isFinite(value)) continue
				if (value < minValue) { minValue = value; minIndex = index }
				if (value > maxValue) { maxValue = value; maxIndex = index }
			}
			if (minIndex >= 0)
				envelope.push({
					column: bucketCount <= 1 ? Math.floor(columns / 2)
						: Math.round(bucket * (columns - 1) / (bucketCount - 1)),
					minIndex: minIndex, maxIndex: maxIndex,
					minValue: minValue, maxValue: maxValue
				})
		}
		return envelope
	}
	function zoomX(factor) {
		var center = (xViewStart + xViewEnd) / 2
		var half = Math.max(0.005, Math.min(0.5, (xViewEnd - xViewStart) / (2 * factor)))
		xViewStart = center - half; xViewEnd = center + half
	}
	function zoomY(factor) {
		var center = (yViewStart + yViewEnd) / 2
		var half = Math.max(0.005, Math.min(0.5, (yViewEnd - yViewStart) / (2 * factor)))
		yViewStart = center - half; yViewEnd = center + half
	}
	function resetView() {
		xViewStart = 0; xViewEnd = 1; yViewStart = 0; yViewEnd = 1
	}
	function zoomToRectangle(start, finish) {
		var left = Math.min(62, Math.max(48, plot.width * 0.16))
		var right = plot.width - 10, top = 27, bottom = plot.height - 34
		var x0 = Math.max(left, Math.min(right, Math.min(start.x, finish.x)))
		var x1 = Math.max(left, Math.min(right, Math.max(start.x, finish.x)))
		var y0 = Math.max(top, Math.min(bottom, Math.min(start.y, finish.y)))
		var y1 = Math.max(top, Math.min(bottom, Math.max(start.y, finish.y)))
		if (x1 - x0 < 12 || y1 - y0 < 12) return
		var oldXSpan = xViewEnd - xViewStart, oldYSpan = yViewEnd - yViewStart
		var xStartFraction = (x0 - left) / Math.max(1, right - left)
		var xEndFraction = (x1 - left) / Math.max(1, right - left)
		var yBottomFraction = (bottom - y1) / Math.max(1, bottom - top)
		var yTopFraction = (bottom - y0) / Math.max(1, bottom - top)
		xViewStart = xViewStart + xStartFraction * oldXSpan
		xViewEnd = xViewStart + (xEndFraction - xStartFraction) * oldXSpan
		yViewStart = yViewStart + yBottomFraction * oldYSpan
		yViewEnd = yViewStart + (yTopFraction - yBottomFraction) * oldYSpan
	}
	radius: 7
	color: backgroundColor
	border.color: gridColor

	Canvas {
		id: plot
		objectName: card.objectName + "Canvas"
		anchors.fill: parent
		anchors.margins: 10
		onPaint: {
			var c = getContext("2d"); c.reset()
			var w = width, h = height
			var left = Math.min(62, Math.max(48, w * 0.16))
			var right = Math.max(left + 20, w - 10)
			var top = 27, bottom = Math.max(top + 20, h - 34)
			var series = card.values || [], plotLabels = card.labels || []
			var plotTimes = card.times || []
			var plotOverlays = card.overlays || []
			var unitScale = card.cachedUnitScale
			function displayValue(value) { return Number(value) * unitScale.factor }
			function tickText(value) {
				if (!isFinite(value)) return "—"
				if (Math.abs(value) >= 10000 || (Math.abs(value) > 0 && Math.abs(value) < 0.001))
					return value.toExponential(1)
				return Number(value.toPrecision(5)).toString()
			}
			function niceStep(rawStep) {
				if (!isFinite(rawStep) || rawStep <= 0) return 1
				var magnitude = Math.pow(10, Math.floor(Math.log(rawStep) / Math.LN10))
				var normalized = rawStep / magnitude
				var rounded = normalized <= 1 ? 1
					: (normalized <= 2 ? 2
					: (normalized <= 2.5 ? 2.5
					: (normalized <= 5 ? 5 : 10)))
				return rounded * magnitude
			}
			c.font = "10px sans-serif"
			c.fillStyle = card.textColor
			c.textAlign = "left"
			c.textBaseline = "alphabetic"
			c.fillText(card.title + (unitScale.unit ? " (" + unitScale.unit + ")" : ""), left, 13)
			if (series.length === 0) {
				c.font = "11px sans-serif"
				c.fillText(card.emptyMessage, left + 5, Math.max(top + 16, h * 0.56))
				return
			}

			var low = card.cachedRangeLow, high = card.cachedRangeHigh
			if (!isFinite(low) || !isFinite(high)) {
				c.fillText("No finite samples are available", left + 5, h * 0.56)
				return
			}
			var tickStep
			if (card.barProfile) {
				// PF profiles use a zero baseline. Keep signed power on the
				// appropriate side of zero while positive-only voltage plots begin
				// exactly at zero.
				low = Math.min(0, low)
				high = Math.max(0, high)
				if (low < 0 && high > 0) {
					var signedExtent = Math.max(-low, high)
					tickStep = niceStep(signedExtent / 2.5)
					var signedLimit = Math.ceil(signedExtent / tickStep) * tickStep
					low = -signedLimit
					high = signedLimit
				} else if (high > 0) {
					tickStep = niceStep(high / 6)
					high = Math.ceil(high / tickStep) * tickStep
				} else if (low < 0) {
					tickStep = niceStep(-low / 6)
					low = Math.floor(low / tickStep) * tickStep
				} else {
					tickStep = 1
					high = 1
				}
			} else if (high === low) {
				var pad = Math.max(Math.abs(high) * 0.08, 1)
				low -= pad; high += pad
			} else {
				var margin = (high - low) * 0.12
				low -= margin; high += margin
			}
			if (!card.barProfile) {
				tickStep = niceStep((high - low) / 5)
				low = Math.floor(low / tickStep) * tickStep
				high = Math.ceil(high / tickStep) * tickStep
			}
			var viewLow = low + (high - low) * card.yViewStart
			var viewHigh = low + (high - low) * card.yViewEnd
			if (viewHigh <= viewLow) { viewLow = low; viewHigh = high }
			function yFor(value) {
				return bottom - (value - viewLow) * (bottom - top) / (viewHigh - viewLow)
			}
			function xForFraction(fraction) {
				return left + (right - left) * (fraction - card.xViewStart) /
					Math.max(0.001, card.xViewEnd - card.xViewStart)
			}
			function xFor(index) {
				if (card.busProfile || plotTimes.length !== series.length || plotTimes.length < 2)
					return xForFraction(index / Math.max(1, series.length - 1))
				var start = Number(plotTimes[0]), end = Number(plotTimes[plotTimes.length - 1])
				var span = end - start
				return span > 0 ? xForFraction((Number(plotTimes[index]) - start) / span)
					: xForFraction(index / Math.max(1, series.length - 1))
			}
			function xForSeries(index, count, seriesTimes) {
				if (seriesTimes && seriesTimes.length === count && seriesTimes.length > 1 &&
					plotTimes.length === series.length && plotTimes.length > 1) {
					var firstTime = Number(plotTimes[0]), lastTime = Number(plotTimes[plotTimes.length - 1])
					var seriesTime = Number(seriesTimes[index])
					return lastTime > firstTime ? xForFraction((seriesTime - firstTime) / (lastTime - firstTime))
						: xForFraction(index / Math.max(1, count - 1))
				}
				return xForFraction(index / Math.max(1, count - 1))
			}
			function sampleAtX(x) {
				var clamped = Math.max(left, Math.min(right, x))
				var fraction = card.xViewStart + (clamped - left) / Math.max(1, right - left) *
					(card.xViewEnd - card.xViewStart)
				return Math.max(0, Math.min(series.length - 1, Math.round(fraction * (series.length - 1))))
			}

			c.font = "9px sans-serif"
			c.textAlign = "right"
			c.textBaseline = "middle"
			if (!card.barProfile) {
				tickStep = niceStep((viewHigh - viewLow) / 5)
				viewLow = Math.floor(viewLow / tickStep) * tickStep
				viewHigh = Math.ceil(viewHigh / tickStep) * tickStep
			}
			var tickCount = Math.max(1, Math.round((viewHigh - viewLow) / tickStep))
			for (var tick = 0; tick <= tickCount; tick++) {
				var fraction = tick / tickCount
				var y = top + (bottom - top) * fraction
				var label = viewHigh - tick * tickStep
				c.beginPath(); c.moveTo(left, y); c.lineTo(right, y)
				c.strokeStyle = card.gridColor; c.lineWidth = 1; c.stroke()
				c.fillStyle = card.textColor
				c.fillText(tickText(label), left - 6, y)
			}
			if (!card.barProfile && low < 0 && high > 0) {
				var zeroY = yFor(0)
				c.beginPath(); c.moveTo(left, zeroY); c.lineTo(right, zeroY)
				c.strokeStyle = card.textColor; c.lineWidth = 1.4; c.stroke()
			}

			if (card.barProfile) {
				var zeroYBar = yFor(0)
				c.beginPath(); c.moveTo(left, zeroYBar); c.lineTo(right, zeroYBar)
				c.strokeStyle = card.textColor; c.lineWidth = 1.3; c.stroke()
				var slot = (right - left) / series.length
				var barW = Math.max(1, Math.min(12, slot * 0.68))
				for (var b = 0; b < series.length; b++) {
					var barValue = displayValue(series[b])
					if (!isFinite(barValue)) continue
					var xBar = left + slot * b + (slot - barW) / 2
					var valueY = yFor(barValue)
					c.fillStyle = barValue < 0 ? "#d95656" : "#28a86b"
					c.fillRect(xBar, Math.min(zeroYBar, valueY), barW,
						Math.max(1, Math.abs(zeroYBar - valueY)))
				}
				if (series.some(function(value) { return Number(value) < 0 }) &&
					series.some(function(value) { return Number(value) > 0 })) {
					c.textAlign = "right"; c.textBaseline = "alphabetic"; c.font = "8px sans-serif"
					c.fillStyle = "#28a86b"; c.fillText("+ Injection", right - 70, 13)
					c.fillStyle = "#d95656"; c.fillText("− Consumption", right, 13)
				}
			} else if (series.length > (right - left) * 2) {
				// Connect each pixel bucket's extrema in sample order. Isolated
				// vertical extrema look like dotted traces when zoomed in.
				var envelope = card.primaryEnvelope || []
				c.beginPath()
				var envelopeStarted = false
				for (var column = 0; column < envelope.length; column++) {
					var bucket = envelope[column]
					var firstIndex = bucket.minIndex <= bucket.maxIndex ? bucket.minIndex : bucket.maxIndex
					var secondIndex = bucket.minIndex <= bucket.maxIndex ? bucket.maxIndex : bucket.minIndex
					var firstValue = bucket.minIndex <= bucket.maxIndex ? bucket.minValue : bucket.maxValue
					var secondValue = bucket.minIndex <= bucket.maxIndex ? bucket.maxValue : bucket.minValue
					if (!envelopeStarted) {
						c.moveTo(xFor(firstIndex), yFor(displayValue(firstValue)))
						envelopeStarted = true
					} else c.lineTo(xFor(firstIndex), yFor(displayValue(firstValue)))
					c.lineTo(xFor(secondIndex), yFor(displayValue(secondValue)))
				}
				c.strokeStyle = card.plotColor; c.lineWidth = 1.6
				c.lineJoin = "round"; c.lineCap = "round"; c.stroke()
			} else {
				c.beginPath(); c.strokeStyle = card.plotColor; c.lineWidth = 1.8
				var started = false
				for (var n = 0; n < series.length; n++) {
					var lineValue = displayValue(series[n])
					if (!isFinite(lineValue)) { started = false; continue }
					if (started) c.lineTo(xFor(n), yFor(lineValue))
					else { c.moveTo(xFor(n), yFor(lineValue)); started = true }
				}
				c.stroke()
			}
			if (!card.barProfile && plotOverlays.length > 0) {
				for (var overlayLineIndex = 0; overlayLineIndex < plotOverlays.length; overlayLineIndex++) {
					var overlay = plotOverlays[overlayLineIndex]
					var overlayLineValues = overlay.values || []
					var overlayLineTimes = overlay.times || []
					c.beginPath(); c.strokeStyle = overlay.color || "#d98b32"; c.lineWidth = 1.8
					if (overlayLineValues.length > (right - left) * 2) {
						var cachedEnvelope = card.overlayEnvelopes[overlayLineIndex] || []
						var overlayEnvelopeStarted = false
						for (var envelopeIndex = 0; envelopeIndex < cachedEnvelope.length; envelopeIndex++) {
							var envelopeBucket = cachedEnvelope[envelopeIndex]
							var envelopeFirstIndex = envelopeBucket.minIndex <= envelopeBucket.maxIndex ? envelopeBucket.minIndex : envelopeBucket.maxIndex
							var envelopeSecondIndex = envelopeBucket.minIndex <= envelopeBucket.maxIndex ? envelopeBucket.maxIndex : envelopeBucket.minIndex
							var envelopeFirstValue = envelopeBucket.minIndex <= envelopeBucket.maxIndex ? envelopeBucket.minValue : envelopeBucket.maxValue
							var envelopeSecondValue = envelopeBucket.minIndex <= envelopeBucket.maxIndex ? envelopeBucket.maxValue : envelopeBucket.minValue
							if (!overlayEnvelopeStarted) {
								c.moveTo(xForSeries(envelopeFirstIndex, overlayLineValues.length, overlayLineTimes), yFor(displayValue(envelopeFirstValue)))
								overlayEnvelopeStarted = true
							} else c.lineTo(xForSeries(envelopeFirstIndex, overlayLineValues.length, overlayLineTimes), yFor(displayValue(envelopeFirstValue)))
							c.lineTo(xForSeries(envelopeSecondIndex, overlayLineValues.length, overlayLineTimes), yFor(displayValue(envelopeSecondValue)))
						}
					} else {
						var overlayStarted = false
						for (var overlayPointIndex = 0; overlayPointIndex < overlayLineValues.length; overlayPointIndex++) {
							var overlayPoint = displayValue(overlayLineValues[overlayPointIndex])
							if (!isFinite(overlayPoint)) { overlayStarted = false; continue }
							var overlayX = xForSeries(overlayPointIndex, overlayLineValues.length, overlayLineTimes)
							if (overlayStarted) c.lineTo(overlayX, yFor(overlayPoint))
							else { c.moveTo(overlayX, yFor(overlayPoint)); overlayStarted = true }
						}
					}
					c.stroke()
					if (overlayLineIndex < 3) {
						c.font = "8px sans-serif"; c.textAlign = "right"; c.textBaseline = "alphabetic"
						c.fillStyle = overlay.color || "#d98b32"
						c.fillText(overlay.name || ("Overlay " + (overlayLineIndex + 1)), right, 13 + overlayLineIndex * 10)
					}
				}
			}
			if (card.selectingZoom && card.zoomStart.x >= 0 && card.zoomCurrent.x >= 0) {
				c.fillStyle = "rgba(84, 200, 176, 0.18)"
				c.strokeStyle = card.plotColor; c.lineWidth = 1
				c.fillRect(card.zoomStart.x, card.zoomStart.y,
					card.zoomCurrent.x - card.zoomStart.x, card.zoomCurrent.y - card.zoomStart.y)
				c.strokeRect(card.zoomStart.x, card.zoomStart.y,
					card.zoomCurrent.x - card.zoomStart.x, card.zoomCurrent.y - card.zoomStart.y)
			}

			c.font = "8px sans-serif"; c.fillStyle = card.textColor
			c.textBaseline = "alphabetic"
			if (card.busProfile && plotLabels.length === series.length) {
				c.textAlign = "left"; c.fillText(plotLabels[0], left, h - 6)
				c.textAlign = "center"
				if (series.length > 2) c.fillText(plotLabels[Math.floor((series.length - 1) / 2)], (left + right) / 2, h - 6)
				c.textAlign = "right"; c.fillText(plotLabels[series.length - 1], right, h - 6)
			} else if (card.busProfile) {
				c.textAlign = "left"; c.fillText("Bus 1", left, h - 6)
				c.textAlign = "right"; c.fillText("Bus " + series.length, right, h - 6)
			} else if (plotTimes.length === series.length && plotTimes.length > 1) {
				var firstPlotTime = Number(plotTimes[0]), lastPlotTime = Number(plotTimes[plotTimes.length - 1])
				var visibleTimeStart = firstPlotTime + (lastPlotTime - firstPlotTime) * card.xViewStart
				var visibleTimeEnd = firstPlotTime + (lastPlotTime - firstPlotTime) * card.xViewEnd
				c.textAlign = "left"; c.fillText(tickText(visibleTimeStart) + " s", left, h - 6)
				c.textAlign = "right"; c.fillText(tickText(visibleTimeEnd) + " s", right, h - 6)
			}

			if (card.hoverX >= left && card.hoverX <= right && series.length > 0) {
				var hoveredIndex = sampleAtX(card.hoverX)
				var hoveredValue = displayValue(series[hoveredIndex])
				if (isFinite(hoveredValue)) {
					var hoverX = xFor(hoveredIndex), hoverY = yFor(hoveredValue)
					c.beginPath(); c.moveTo(hoverX, top); c.lineTo(hoverX, bottom)
					c.strokeStyle = card.textColor; c.lineWidth = 1; c.stroke()
					c.beginPath(); c.arc(hoverX, hoverY, 3.5, 0, Math.PI * 2)
					c.fillStyle = card.plotColor; c.fill()
					var xText = ""
					if (card.busProfile && plotLabels.length === series.length)
						xText = plotLabels[hoveredIndex]
					else if (plotTimes.length === series.length)
						xText = tickText(Number(plotTimes[hoveredIndex])) + " s"
					else xText = "Sample " + (hoveredIndex + 1)
					var tooltipText = xText + "  ·  " + tickText(hoveredValue) + " " + unitScale.unit
					c.font = "9px sans-serif"
					var tooltipWidth = Math.min(right - left, c.measureText(tooltipText).width + 14)
					var tooltipX = Math.max(left, Math.min(right - tooltipWidth, hoverX + 9))
					var tooltipY = Math.max(top, Math.min(bottom - 24, hoverY - 28))
					c.fillStyle = card.tooltipBackgroundColor
					c.fillRect(tooltipX, tooltipY, tooltipWidth, 21)
					c.strokeStyle = card.gridColor; c.lineWidth = 1
					c.strokeRect(tooltipX, tooltipY, tooltipWidth, 21)
					c.fillStyle = card.textColor; c.textAlign = "left"; c.textBaseline = "middle"
					c.fillText(tooltipText, tooltipX + 7, tooltipY + 10.5, tooltipWidth - 12)
				}
			}
		}
		Component.onCompleted: { card.rebuildRenderCache(); requestPaint() }
		onWidthChanged: { card.rebuildRenderCache(); requestPaint() }
		onHeightChanged: requestPaint()
	}
	HoverHandler {
		target: plot
		acceptedDevices: PointerDevice.Mouse
		onPointChanged: {
			card.hoverX = point.position.x
			card.hoverY = point.position.y
			plot.requestPaint()
		}
		onHoveredChanged: {
			if (!hovered) { card.hoverX = -1; card.hoverY = -1; plot.requestPaint() }
		}
	}
	DragHandler {
		id: rectangleZoomHandler
		enabled: !card.barProfile
		target: null
		acceptedButtons: Qt.LeftButton
		onActiveChanged: {
			if (active) {
					var position = plot.mapFromItem(card, centroid.position.x, centroid.position.y)
					card.zoomStart = position
					card.zoomCurrent = position
				card.selectingZoom = true
			} else {
				var finish = card.zoomCurrent
				card.selectingZoom = false
				card.zoomToRectangle(card.zoomStart, finish)
				card.zoomStart = Qt.point(-1, -1)
				card.zoomCurrent = Qt.point(-1, -1)
			}
		}
		onCentroidChanged: if (active) card.zoomCurrent = plot.mapFromItem(card, centroid.position.x, centroid.position.y)
	}
	DragHandler {
		id: plotPanHandler
		enabled: !card.barProfile
		target: null
		acceptedButtons: Qt.MiddleButton
		onActiveChanged: if (active) card.panTranslation = translation
		onTranslationChanged: if (active) {
			var dx = translation.x - card.panTranslation.x
			var dy = translation.y - card.panTranslation.y
			var left = Math.min(62, Math.max(48, plot.width * 0.16))
			var right = plot.width - 10, top = 27, bottom = plot.height - 34
			var xShift = -dx / Math.max(1, right - left) * (card.xViewEnd - card.xViewStart)
			var yShift = dy / Math.max(1, bottom - top) * (card.yViewEnd - card.yViewStart)
			card.xViewStart += xShift; card.xViewEnd += xShift
			card.yViewStart -= yShift; card.yViewEnd -= yShift
			card.panTranslation = translation
		}
	}
	Connections {
		target: guiController
		function onResultsChanged() { plot.requestPaint() }
	}
	Connections {
		target: card
		function onValuesChanged() { card.rebuildRenderCache(); plot.requestPaint() }
		function onTimesChanged() { card.rebuildRenderCache(); plot.requestPaint() }
		function onOverlaysChanged() { card.rebuildRenderCache(); plot.requestPaint() }
		function onUnitChanged() { card.rebuildRenderCache(); plot.requestPaint() }
		function onLabelsChanged() { plot.requestPaint() }
		function onXViewStartChanged() { card.rebuildRenderCache(); plot.requestPaint() }
		function onXViewEndChanged() { card.rebuildRenderCache(); plot.requestPaint() }
		function onYViewStartChanged() { plot.requestPaint() }
		function onYViewEndChanged() { plot.requestPaint() }
		function onSelectingZoomChanged() { plot.requestPaint() }
		function onZoomStartChanged() { plot.requestPaint() }
		function onZoomCurrentChanged() { plot.requestPaint() }
		function onTitleChanged() { plot.requestPaint() }
		function onEmptyMessageChanged() { plot.requestPaint() }
		function onBusProfileChanged() { plot.requestPaint() }
		function onBarProfileChanged() { plot.requestPaint() }
		function onPlotColorChanged() { plot.requestPaint() }
		function onGridColorChanged() { plot.requestPaint() }
		function onTextColorChanged() { plot.requestPaint() }
		function onBackgroundColorChanged() { plot.requestPaint() }
		function onTooltipBackgroundColorChanged() { plot.requestPaint() }
	}
}
