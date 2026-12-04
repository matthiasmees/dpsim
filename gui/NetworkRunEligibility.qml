import QtQuick

QtObject {
	property var hostWindow
	property var controller

	function canRunCase() {
		if (controller.running || controller.previewing || controller.layouting) return false
		if (hostWindow.isCppReadonly()) return false
		if (hostWindow.isGenericCxxExample()) return true
		var config = hostWindow.networkConfiguration
		if (hostWindow.isEmtCanvas()) {
			var nativeBuses = config.buses || [], nativeComponents = config.emt3Components || []
			return nativeBuses.length > 0 && nativeComponents.length > 0
		}
		if (controller.templateId === "ieee39" || controller.templateId === "ieee118" || controller.templateId === "cim-import") return true
		var isIeee9 = controller.templateId === "ieee9-pf"
		var loads = isIeee9 ? (config.extraLoads || []) : (config.loads || [])
		var lines = isIeee9 ? (config.extraLines || []) : (config.lines || [])
		var transformers = isIeee9 ? (config.extraTransformers || []) : []
		for (var i = 0; i < loads.length; i++) if (!loads[i].bus) return false
		for (var j = 0; j < lines.length; j++) if (!lines[j].from || !lines[j].to) return false
		for (var k = 0; k < transformers.length; k++) if (!transformers[k].from || !transformers[k].to) return false
		if (!isIeee9) {
			var buses = config.buses || [], seen = {}, stack = [config.sourceBus]
			while (stack.length) {
				var current = stack.pop()
				if (seen[current]) continue
				seen[current] = true
				for (var edge = 0; edge < lines.length; edge++) {
					if (lines[edge].from === current && !seen[lines[edge].to]) stack.push(lines[edge].to)
					if (lines[edge].to === current && !seen[lines[edge].from]) stack.push(lines[edge].from)
				}
			}
			for (var b = 0; b < buses.length; b++) if (!seen[buses[b].id]) return false
		} else {
			var ieeeBuses = config.layoutBuses || [], extraLines = config.extraLines || [], extraTransformers = config.extraTransformers || []
			var connected = {}, ieeeStack = ["BUS1"]
			var edges = [["BUS5","BUS4"],["BUS6","BUS4"],["BUS7","BUS5"],["BUS9","BUS6"],["BUS7","BUS8"],["BUS8","BUS9"],["BUS1","BUS4"],["BUS2","BUS7"],["BUS3","BUS9"]]
			for (var el = 0; el < extraLines.length; el++) edges.push([extraLines[el].from, extraLines[el].to])
			for (var et = 0; et < extraTransformers.length; et++) edges.push([extraTransformers[et].from, extraTransformers[et].to])
			while (ieeeStack.length) {
				var here = ieeeStack.pop()
				if (connected[here]) continue
				connected[here] = true
				for (var ie = 0; ie < edges.length; ie++) {
					if (edges[ie][0] === here && !connected[edges[ie][1]]) ieeeStack.push(edges[ie][1])
					if (edges[ie][1] === here && !connected[edges[ie][0]]) ieeeStack.push(edges[ie][0])
				}
			}
			for (var eb = 0; eb < ieeeBuses.length; eb++) if (!connected[ieeeBuses[eb].id]) return false
		}
		return true
	}
}
