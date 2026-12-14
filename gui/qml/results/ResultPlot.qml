import QtQuick
import "EngineeringUnits.js" as EngineeringUnits
import "PlotRenderData.js" as PlotRenderData

Rectangle {
	id: card
	property string title: "Voltage"
	property string primaryLegendName: ""
	property string unit: "V"
	property var values: []
	property var times: []
	property real timeDomainStart: NaN
	property real timeDomainEnd: NaN
	property var labels: []
	property var overlays: []
	property bool busProfile: false
	property bool barProfile: false
	property bool xGridEnabled: false
	property color plotColor: "#087e70"
	property color textColor: "#687687"
	property color gridColor: "#dce3e9"
	property color backgroundColor: "#f2f1ec"
	property color tooltipBackgroundColor: "#efeee9"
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
	property var primaryExtremaIndex: null
	property var overlayExtremaIndexes: []
	property var primaryEnvelope: []
	property var overlayEnvelopes: []
	property int renderCacheColumns: 0
	property int renderCacheGeneration: 0
	property int rangeCacheGeneration: 0
	property point zoomStart: Qt.point(-1, -1)
	property point zoomCurrent: Qt.point(-1, -1)
	property point panTranslation: Qt.point(0, 0)
	property bool selectingZoom: false
	onXViewStartChanged: { rebuildEnvelopeCache(); plot.requestPaint() }
	onXViewEndChanged: { rebuildEnvelopeCache(); plot.requestPaint() }
	onYViewStartChanged: plot.requestPaint()
	onYViewEndChanged: plot.requestPaint()
	onXGridEnabledChanged: plot.requestPaint()
	function rebuildRangeCache() {
		var samples = values || [], overlayList = overlays || []
		var unitScale = EngineeringUnits.plotScale(samples, unit, overlayList)
		var low = primaryExtremaIndex
			? primaryExtremaIndex.minimumValue * unitScale.factor : Infinity
		var high = primaryExtremaIndex
			? primaryExtremaIndex.maximumValue * unitScale.factor : -Infinity
		for (var overlayIndex = 0; overlayIndex < overlayExtremaIndexes.length; overlayIndex++) {
			var extrema = overlayExtremaIndexes[overlayIndex]
			low = Math.min(low, extrema.minimumValue * unitScale.factor)
			high = Math.max(high, extrema.maximumValue * unitScale.factor)
		}
		cachedUnitScale = unitScale
		cachedRangeLow = low
		cachedRangeHigh = high
		rangeCacheGeneration++
	}
	function rebuildExtremaCache() {
		var overlayList = overlays || []
		primaryExtremaIndex = PlotRenderData.buildExtremaIndex(values || [])
		var indexes = []
		for (var overlayIndex = 0; overlayIndex < overlayList.length; overlayIndex++)
			indexes.push(PlotRenderData.buildExtremaIndex(overlayList[overlayIndex].values || []))
		overlayExtremaIndexes = indexes
	}
	function rebuildEnvelopeCache() {
		var samples = values || [], overlayList = overlays || []
		var canvasWidth = plot ? plot.width : Math.max(1, width - 20)
		var left = Math.min(62, Math.max(48, canvasWidth * 0.16))
		var right = Math.max(left + 20, canvasWidth - 10)
		var columns = Math.max(1, Math.floor(right - left))
		var domain = resolvedTimeBounds(), sampleStart = 0, sampleEnd = 1
		if (domain.valid && times.length === samples.length && times.length > 1) {
			var sampleFirst = Number(times[0]), sampleLast = Number(times[times.length - 1])
			if (sampleLast > sampleFirst) {
				var span = domain.end - domain.start
				sampleStart = Math.max(0, Math.min(1,
					(domain.start + xViewStart * span - sampleFirst) / (sampleLast - sampleFirst)))
				sampleEnd = Math.max(sampleStart, Math.min(1,
					(domain.start + xViewEnd * span - sampleFirst) / (sampleLast - sampleFirst)))
			}
		}
		var newOverlayEnvelopes = []
		for (var overlayIndex = 0; overlayIndex < overlayList.length; overlayIndex++) {
			var overlayValues = overlayList[overlayIndex].values || []
			newOverlayEnvelopes.push(PlotRenderData.buildEnvelope(
				overlayValues, columns, sampleStart, sampleEnd,
				overlayExtremaIndexes[overlayIndex]))
		}
		primaryEnvelope = PlotRenderData.buildEnvelope(
			samples, columns, sampleStart, sampleEnd, primaryExtremaIndex)
		overlayEnvelopes = newOverlayEnvelopes
		renderCacheColumns = columns
		renderCacheGeneration++
	}
	function rebuildRenderCache() {
		rebuildExtremaCache()
		rebuildRangeCache()
		rebuildEnvelopeCache()
	}
	function zoomX(factor) {
		var center = (xViewStart + xViewEnd) / 2
		var span = Math.max(0.000001, Math.min(1, (xViewEnd - xViewStart) / factor))
		center = Math.max(span / 2, Math.min(1 - span / 2, center))
		xViewStart = center - span / 2; xViewEnd = center + span / 2
	}
	function zoomY(factor) {
		var center = (yViewStart + yViewEnd) / 2
		var span = Math.max(0.000001, Math.min(1, (yViewEnd - yViewStart) / factor))
		center = Math.max(span / 2, Math.min(1 - span / 2, center))
		yViewStart = center - span / 2; yViewEnd = center + span / 2
	}
	function resolvedTimeBounds() {
		var first = times.length ? Number(times[0]) : NaN
		var last = times.length ? Number(times[times.length - 1]) : NaN
		var start = isFinite(timeDomainStart) ? timeDomainStart : first
		var end = isFinite(timeDomainEnd) ? timeDomainEnd : last
		return {valid: isFinite(start) && isFinite(end) && end > start,
			start: start, end: end}
	}
	function clampViewRange(start, end) {
		var span = Math.max(0.000001, Math.min(1, end - start))
		start = Math.max(0, Math.min(1 - span, start))
		return {start: start, end: start + span}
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
		var xRange = clampViewRange(xViewStart, xViewEnd)
		var yRange = clampViewRange(yViewStart, yViewEnd)
		xViewStart = xRange.start; xViewEnd = xRange.end
		yViewStart = yRange.start; yViewEnd = yRange.end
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
			function tickText(value) { return PlotRenderData.tickText(value) }
			function niceStep(rawStep) { return PlotRenderData.niceStep(rawStep) }
			function axisTickText(value, step) {
				if (!isFinite(value) || !isFinite(step) || step <= 0)
					return tickText(value)
				if (Math.abs(value) >= 10000 || (Math.abs(value) > 0 && Math.abs(value) < 0.001))
					return value.toExponential(1)
				var exponent = Math.floor(Math.log(step) / Math.LN10)
				var normalized = step / Math.pow(10, exponent)
				var decimals = Math.max(0, -exponent + (normalized > 2.01 && normalized < 2.99 ? 1 : 0))
				return Number(value.toFixed(Math.min(12, decimals))).toString()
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
				var bounds = card.resolvedTimeBounds(), span = bounds.end - bounds.start
				return bounds.valid ? xForFraction((Number(plotTimes[index]) - bounds.start) / span)
					: xForFraction(index / Math.max(1, series.length - 1))
			}
			function xForSeries(index, count, seriesTimes) {
				if (seriesTimes && seriesTimes.length === count && seriesTimes.length > 1 &&
					plotTimes.length === series.length && plotTimes.length > 1) {
					var domain = card.resolvedTimeBounds()
					var firstTime = domain.start, lastTime = domain.end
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
				if (plotTimes.length === series.length && plotTimes.length > 1) {
					var domain = card.resolvedTimeBounds()
					var target = domain.start + fraction * (domain.end - domain.start)
					var lowIndex = 0, highIndex = plotTimes.length - 1
					while (lowIndex < highIndex) {
						var middle = Math.floor((lowIndex + highIndex) / 2)
						if (Number(plotTimes[middle]) < target) lowIndex = middle + 1
						else highIndex = middle
					}
					if (lowIndex > 0 && Math.abs(Number(plotTimes[lowIndex - 1]) - target) <
						Math.abs(Number(plotTimes[lowIndex]) - target)) lowIndex--
					return lowIndex
				}
				return Math.max(0, Math.min(series.length - 1, Math.round(fraction * (series.length - 1))))
			}

			c.font = "9px sans-serif"
			c.textAlign = "right"
			c.textBaseline = "middle"
			if (!card.barProfile)
				tickStep = niceStep((viewHigh - viewLow) / 5)
			var firstTick = Math.ceil(viewLow / tickStep) * tickStep
			var lastTick = Math.floor(viewHigh / tickStep) * tickStep
			var tickCount = Math.max(0, Math.floor((lastTick - firstTick) / tickStep + 0.5))
			for (var tick = 0; tick <= tickCount; tick++) {
				var label = firstTick + tick * tickStep
				var y = yFor(label)
				c.beginPath(); c.moveTo(left, y); c.lineTo(right, y)
				c.strokeStyle = card.gridColor; c.lineWidth = 1; c.stroke()
				c.fillStyle = card.textColor
				c.fillText(axisTickText(label, tickStep), left - 6, y)
			}
			var timeBoundsForGrid = card.resolvedTimeBounds()
			var hasTimeAxis = !card.barProfile && !card.busProfile &&
				timeBoundsForGrid.valid && plotTimes.length === series.length &&
				plotTimes.length > 1
			var visibleTimeStart = timeBoundsForGrid.start +
				(timeBoundsForGrid.end - timeBoundsForGrid.start) * card.xViewStart
			var visibleTimeEnd = timeBoundsForGrid.start +
				(timeBoundsForGrid.end - timeBoundsForGrid.start) * card.xViewEnd
			if (card.xGridEnabled && hasTimeAxis && visibleTimeEnd > visibleTimeStart) {
				var xTickStep = niceStep((visibleTimeEnd - visibleTimeStart) / 5)
				var firstXTick = Math.ceil(visibleTimeStart / xTickStep - 1e-10) * xTickStep
				var lastXTick = Math.floor(visibleTimeEnd / xTickStep + 1e-10) * xTickStep
				var xTickCount = Math.min(20, Math.max(0,
					Math.floor((lastXTick - firstXTick) / xTickStep + 0.5)))
				c.save()
				c.beginPath(); c.rect(left, top, right - left, bottom - top); c.clip()
				c.strokeStyle = card.gridColor; c.lineWidth = 0.8; c.globalAlpha = 0.55
				for (var xTickIndex = 0; xTickIndex <= xTickCount; xTickIndex++) {
					var xTickValue = firstXTick + xTickIndex * xTickStep
					var xFraction = (xTickValue - timeBoundsForGrid.start) /
						(timeBoundsForGrid.end - timeBoundsForGrid.start)
					var xPixel = xForFraction(xFraction)
					c.beginPath(); c.moveTo(xPixel, top); c.lineTo(xPixel, bottom); c.stroke()
				}
				c.restore()
				c.globalAlpha = 1
				c.font = "8px sans-serif"; c.fillStyle = card.textColor
				c.textAlign = "center"; c.textBaseline = "alphabetic"
				for (var xLabelIndex = 0; xLabelIndex <= xTickCount; xLabelIndex++) {
					var xLabelValue = firstXTick + xLabelIndex * xTickStep
					var xLabelFraction = (xLabelValue - timeBoundsForGrid.start) /
						(timeBoundsForGrid.end - timeBoundsForGrid.start)
					var xLabelPixel = xForFraction(xLabelFraction)
					c.fillText(axisTickText(xLabelValue, xTickStep) + " s",
						xLabelPixel, h - 6, Math.max(26, (right - left) / 7))
				}
			}
			if (!card.barProfile && low < 0 && high > 0) {
				var zeroY = yFor(0)
				c.beginPath(); c.moveTo(left, zeroY); c.lineTo(right, zeroY)
				c.strokeStyle = card.textColor; c.lineWidth = 1.4; c.stroke()
			}

			c.save()
			c.beginPath(); c.rect(left, top, right - left, bottom - top); c.clip()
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
				if (series.length === 1 && isFinite(Number(series[0]))) {
					c.beginPath()
					c.arc(xFor(0), yFor(displayValue(series[0])), 3, 0, Math.PI * 2)
					c.fillStyle = card.plotColor
					c.fill()
				}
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
				}
			}
			c.restore()
			var legendRow = 0
			if (card.primaryLegendName.length > 0) {
				c.font = "8px sans-serif"; c.textAlign = "right"; c.textBaseline = "alphabetic"
				c.fillStyle = card.plotColor
				c.fillText(card.primaryLegendName, right, 13, Math.max(40, right - left - 8))
				legendRow = 1
			}
			for (var legendIndex = 0; legendIndex < Math.min(3, plotOverlays.length); legendIndex++) {
				c.font = "8px sans-serif"; c.textAlign = "right"; c.textBaseline = "alphabetic"
				c.fillStyle = plotOverlays[legendIndex].color || "#d98b32"
				c.fillText(plotOverlays[legendIndex].name || ("Overlay " + (legendIndex + 1)),
					right, 13 + (legendRow + legendIndex) * 10,
					Math.max(40, right - left - 8))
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
			} else if (plotTimes.length === series.length && plotTimes.length > 1 &&
				(!card.xGridEnabled || !hasTimeAxis)) {
				var timeBounds = card.resolvedTimeBounds()
				var firstPlotTime = timeBounds.start, lastPlotTime = timeBounds.end
				var visibleTimeStart = firstPlotTime + (lastPlotTime - firstPlotTime) * card.xViewStart
				var visibleTimeEnd = firstPlotTime + (lastPlotTime - firstPlotTime) * card.xViewEnd
				c.textAlign = "left"; c.fillText(tickText(visibleTimeStart) + " s", left, h - 6)
				c.textAlign = "right"; c.fillText(tickText(visibleTimeEnd) + " s", right, h - 6)
			}

			if (card.hoverX >= left && card.hoverX <= right && series.length > 0) {
				var hoveredIndex = sampleAtX(card.hoverX)
				var hoveredValue = displayValue(series[hoveredIndex])
				if (isFinite(hoveredValue)) {
					var sampleX = xFor(hoveredIndex), hoverY = yFor(hoveredValue)
					c.beginPath(); c.moveTo(card.hoverX, top); c.lineTo(card.hoverX, bottom)
					c.strokeStyle = card.textColor; c.lineWidth = 1; c.stroke()
					c.beginPath(); c.arc(sampleX, hoverY, 3.5, 0, Math.PI * 2)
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
					var tooltipX = Math.max(left, Math.min(right - tooltipWidth, sampleX + 9))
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
		onWidthChanged: { card.rebuildEnvelopeCache(); requestPaint() }
		onHeightChanged: requestPaint()
	}
	MouseArea {
		id: plotCursorArea
		objectName: card.objectName + "CursorArea"
		anchors.fill: plot
		hoverEnabled: true
		acceptedButtons: Qt.NoButton
		cursorShape: Qt.CrossCursor
		onPositionChanged: function(mouse) {
			card.hoverX = mouse.x
			card.hoverY = mouse.y
			plot.requestPaint()
		}
		onExited: {
			card.hoverX = -1
			card.hoverY = -1
			plot.requestPaint()
		}
	}
	DragHandler {
		id: rectangleZoomHandler
		parent: plot
		enabled: !card.barProfile
		target: null
		acceptedButtons: Qt.LeftButton
		onActiveChanged: {
			if (active) {
				var position = centroid.position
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
		onCentroidChanged: if (active) card.zoomCurrent = centroid.position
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
			var xRange = card.clampViewRange(card.xViewStart + xShift, card.xViewEnd + xShift)
			var yRange = card.clampViewRange(card.yViewStart - yShift, card.yViewEnd - yShift)
			card.xViewStart = xRange.start; card.xViewEnd = xRange.end
			card.yViewStart = yRange.start; card.yViewEnd = yRange.end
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
		function onTimesChanged() { card.rebuildEnvelopeCache(); plot.requestPaint() }
		function onTimeDomainStartChanged() { card.rebuildEnvelopeCache(); plot.requestPaint() }
		function onTimeDomainEndChanged() { card.rebuildEnvelopeCache(); plot.requestPaint() }
		function onOverlaysChanged() { card.rebuildRenderCache(); plot.requestPaint() }
		function onUnitChanged() { card.rebuildRangeCache(); plot.requestPaint() }
		function onLabelsChanged() { plot.requestPaint() }
		function onXViewStartChanged() { card.rebuildEnvelopeCache(); plot.requestPaint() }
		function onXViewEndChanged() { card.rebuildEnvelopeCache(); plot.requestPaint() }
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
