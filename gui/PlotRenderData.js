// SPDX-License-Identifier: MPL-2.0
.pragma library

function buildExtremaIndex(samples) {
    var count = samples.length
    var desiredBlockSize = Math.max(1, Math.ceil(count / 32768))
    var blockSize = 16
    while (blockSize < desiredBlockSize) blockSize *= 2
    var blockCount = Math.ceil(count / blockSize)
    var leafCount = 1
    while (leafCount < blockCount) leafCount *= 2
    var nodeCount = leafCount * 2
    var minimumValues = new Array(nodeCount)
    var minimumIndices = new Array(nodeCount)
    var maximumValues = new Array(nodeCount)
    var maximumIndices = new Array(nodeCount)
    for (var node = 0; node < nodeCount; node++) {
        minimumValues[node] = Infinity
        minimumIndices[node] = -1
        maximumValues[node] = -Infinity
        maximumIndices[node] = -1
    }

    for (var block = 0; block < blockCount; block++) {
        var first = block * blockSize
        var last = Math.min(count, first + blockSize)
        var minValue = Infinity, minIndex = -1
        var maxValue = -Infinity, maxIndex = -1
        for (var index = first; index < last; index++) {
            var value = Number(samples[index])
            if (!isFinite(value)) continue
            if (value < minValue) { minValue = value; minIndex = index }
            if (value > maxValue) { maxValue = value; maxIndex = index }
        }
        var leaf = leafCount + block
        minimumValues[leaf] = minValue
        minimumIndices[leaf] = minIndex
        maximumValues[leaf] = maxValue
        maximumIndices[leaf] = maxIndex
    }

    for (var parent = leafCount - 1; parent > 0; parent--) {
        var left = parent * 2, right = left + 1
        var leftMinIndex = minimumIndices[left], rightMinIndex = minimumIndices[right]
        if (rightMinIndex >= 0 &&
            (leftMinIndex < 0 || minimumValues[right] < minimumValues[left] ||
             (minimumValues[right] === minimumValues[left] && rightMinIndex < leftMinIndex))) {
            minimumValues[parent] = minimumValues[right]
            minimumIndices[parent] = rightMinIndex
        } else {
            minimumValues[parent] = minimumValues[left]
            minimumIndices[parent] = leftMinIndex
        }
        var leftMaxIndex = maximumIndices[left], rightMaxIndex = maximumIndices[right]
        if (rightMaxIndex >= 0 &&
            (leftMaxIndex < 0 || maximumValues[right] > maximumValues[left] ||
             (maximumValues[right] === maximumValues[left] && rightMaxIndex < leftMaxIndex))) {
            maximumValues[parent] = maximumValues[right]
            maximumIndices[parent] = rightMaxIndex
        } else {
            maximumValues[parent] = maximumValues[left]
            maximumIndices[parent] = leftMaxIndex
        }
    }

    return {
        sampleCount: count, blockSize: blockSize, leafCount: leafCount,
        minimumValues: minimumValues, minimumIndices: minimumIndices,
        maximumValues: maximumValues, maximumIndices: maximumIndices,
        minimumValue: minimumValues[1], minimumIndex: minimumIndices[1],
        maximumValue: maximumValues[1], maximumIndex: maximumIndices[1]
    }
}

function queryExtrema(samples, index, start, end) {
    var minimum = Infinity, minimumIndex = -1
    var maximum = -Infinity, maximumIndex = -1
    function includeValue(sampleIndex) {
        var value = Number(samples[sampleIndex])
        if (!isFinite(value)) return
        if (value < minimum ||
            (value === minimum && (minimumIndex < 0 || sampleIndex < minimumIndex))) {
            minimum = value
            minimumIndex = sampleIndex
        }
        if (value > maximum ||
            (value === maximum && (maximumIndex < 0 || sampleIndex < maximumIndex))) {
            maximum = value
            maximumIndex = sampleIndex
        }
    }
    function includeNode(node) {
        var candidateMinIndex = index.minimumIndices[node]
        if (candidateMinIndex >= 0 &&
            (index.minimumValues[node] < minimum ||
             (index.minimumValues[node] === minimum &&
              (minimumIndex < 0 || candidateMinIndex < minimumIndex)))) {
            minimum = index.minimumValues[node]
            minimumIndex = candidateMinIndex
        }
        var candidateMaxIndex = index.maximumIndices[node]
        if (candidateMaxIndex >= 0 &&
            (index.maximumValues[node] > maximum ||
             (index.maximumValues[node] === maximum &&
              (maximumIndex < 0 || candidateMaxIndex < maximumIndex)))) {
            maximum = index.maximumValues[node]
            maximumIndex = candidateMaxIndex
        }
    }

    var blockSize = index.blockSize
    while (start < end && start % blockSize !== 0)
        includeValue(start++)
    while (start < end && end % blockSize !== 0)
        includeValue(--end)
    var left = index.leafCount + start / blockSize
    var right = index.leafCount + end / blockSize
    while (left < right) {
        if (left % 2 === 1) includeNode(left++)
        if (right % 2 === 1) includeNode(--right)
        left = Math.floor(left / 2)
        right = Math.floor(right / 2)
    }
    return {minValue: minimum, minIndex: minimumIndex,
            maxValue: maximum, maxIndex: maximumIndex}
}

function buildEnvelope(samples, columns, viewStart, viewEnd, extremaIndex) {
    var count = samples.length
    if (count <= columns * 2) return []
    var queryIndex = extremaIndex && extremaIndex.sampleCount === count
        ? extremaIndex : buildExtremaIndex(samples)
    var first = Math.max(0, Math.min(count - 1, Math.floor(viewStart * (count - 1))))
    var last = Math.max(first, Math.min(count - 1, Math.ceil(viewEnd * (count - 1))))
    var visibleCount = last - first + 1
    var bucketCount = Math.max(1, Math.min(columns, visibleCount))
    var envelope = []
    for (var bucket = 0; bucket < bucketCount; bucket++) {
        var start = first + Math.floor(bucket * visibleCount / bucketCount)
        var end = Math.max(start + 1, first + Math.floor((bucket + 1) * visibleCount / bucketCount))
        var extrema = queryExtrema(samples, queryIndex, start, Math.min(last + 1, end))
        var minIndex = extrema.minIndex, maxIndex = extrema.maxIndex
        var minValue = extrema.minValue, maxValue = extrema.maxValue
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

function tickText(value) {
    if (!isFinite(value)) return "—"
    if (Math.abs(value) >= 10000 || (Math.abs(value) > 0 && Math.abs(value) < 0.001))
        return value.toExponential(1)
    return Number(value.toPrecision(5)).toString()
}
