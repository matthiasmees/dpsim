import QtQuick
import "ParameterTableModel.js" as ParameterTableModel

QtObject {
	id: root
	property var hostWindow
	property var controller
	property var scrollView: null
	property string search: ""
	property string sortKey: "name"
	property bool sortAscending: true
	property var selection: ({})
	property var allRows: []
	property var visibleRows: []
	property var visibleColumns: []
	property bool dataDirty: true
	property string bulkError: ""

	function parameterTableCategory(kind) { return ParameterTableModel.parameterTableCategory(kind) }
	function parameterTableKind(item, listKey) { return ParameterTableModel.parameterTableKind(item, listKey) }
	function parameterBusDisplayName(id, config) { return ParameterTableModel.parameterBusDisplayName(id, config) }
	function parameterModelLabel(kind) { return controller.componentModelDisplayLabel(kind) || ParameterTableModel.parameterModelLabel(kind) }
	function parameterDisplayName(kind, item, index, config) { return ParameterTableModel.parameterDisplayName(kind, item, index, config, controller.componentModelDisplayLabel(kind)) }
	function parameterValueLabel(key) { return ParameterTableModel.parameterValueLabel(key) }
	function parameterTableDisplayValue(value) { return ParameterTableModel.parameterTableDisplayValue(value) }
	function buildParameterTableRows() {
		return ParameterTableModel.buildRows(hostWindow.networkConfiguration, {
			genericCxx: hostWindow.isGenericCxxExample(),
			templateId: controller.templateId,
			modelLabel: function(kind) { return controller.componentModelDisplayLabel(kind) },
			isEditable: function(id, key) { return controller.isComponentParameterEditable(id, key) },
			isDisplayable: function(id, key, kind, listKey) { return controller.isComponentParameterDisplayable(id, key, kind, listKey) }
		})
	}
	function allParameterTableRows() {
		if (dataDirty) {
			allRows = buildParameterTableRows()
			dataDirty = false
		}
		return allRows
	}
	function refreshParameterTableData() {
		dataDirty = true
		if (hostWindow.parameterTableExpanded) {
			// C++ topology imports expose parameters on components, not bus rows.
			// Open the first category that actually has model data so the overview
			// does not appear blank on its default Buses tab.
			allRows = buildParameterTableRows()
			dataDirty = false
			if (hostWindow.isGenericCxxExample()) {
				var currentHasValues = false
				for (var i = 0; i < allRows.length; i++) {
					var row = allRows[i]
					if (row.category === hostWindow.parameterTableTabIndex && row.editable.length > 0) {
						currentHasValues = true
						break
					}
				}
				if (!currentHasValues) {
					for (var category = 0; category < 8; category++) {
						var hasValues = false
						for (var rowIndex = 0; rowIndex < allRows.length; rowIndex++) {
							var candidate = allRows[rowIndex]
							if (candidate.category === category && candidate.editable.length > 0) {
								hasValues = true
								break
							}
						}
						if (hasValues) {
							hostWindow.parameterTableTabIndex = category
							break
						}
					}
				}
			}
			refreshParameterTableView()
		}
	}
	function refreshParameterTableView() {
		if (dataDirty) {
			allRows = buildParameterTableRows()
			dataDirty = false
		}
		var query = search.trim().toLowerCase()
		var rows = allRows.filter(function(row) {
			return row.category === hostWindow.parameterTableTabIndex && (!query ||
				[row.name, row.id, row.kind, row.connected].join(" ").toLowerCase().indexOf(query) >= 0)
		})
		var key = sortKey, ascending = sortAscending
		rows.sort(function(a, b) {
			if (query) {
				var aExact = String(a.id || "").toLowerCase() === query ||
					String(a.name || "").toLowerCase() === query
				var bExact = String(b.id || "").toLowerCase() === query ||
					String(b.name || "").toLowerCase() === query
				if (aExact !== bExact) return aExact ? -1 : 1
			}
			var av = String(a[key] || "").toLowerCase(), bv = String(b[key] || "").toLowerCase()
			return (av < bv ? -1 : (av > bv ? 1 : 0)) * (ascending ? 1 : -1)
		})
		visibleRows = rows
		var columns = ({}), result = []
		for (var i = 0; i < rows.length; i++)
			for (var p = 0; p < rows[i].editable.length; p++) {
				var parameter = rows[i].editable[p]
				if (!columns[parameter.key]) columns[parameter.key] = {key:parameter.key, label:parameter.label, maxValue:0}
				var numericValue = Number(parameter.value)
				if (isFinite(numericValue)) columns[parameter.key].maxValue = Math.max(columns[parameter.key].maxValue, Math.abs(numericValue))
			}
		for (var columnKey in columns) {
			var column = columns[columnKey]
			var view = hostWindow.engineeringParameterView(columnKey, column.maxValue, column.label)
			column.factor = view ? view.factor : 1
			column.label = view ? view.label : column.label
			result.push(column)
		}
		result.sort(function(a, b) {
			var left = String(a.label).toLowerCase(), right = String(b.label).toLowerCase()
			return left < right ? -1 : (left > right ? 1 : a.key.localeCompare(b.key))
		})
		visibleColumns = result
	}
	function parameterTableValueForComponent(id, key) {
		var rows = allParameterTableRows()
		for (var i = 0; i < rows.length; i++) {
			if (rows[i].id !== id) continue
			for (var p = 0; p < rows[i].editable.length; p++)
				if (rows[i].editable[p].key === key) return rows[i].editable[p].value
		}
		return undefined
	}
	function parameterTableRows() {
		return visibleRows
	}
	function parameterTableColumns() {
		return visibleColumns
	}
	function parameterTableColumnValue(row, key) {
		for (var i = 0; i < row.editable.length; i++)
			if (row.editable[i].key === key) return row.editable[i]
		return null
	}
	function parameterTableContentWidth() {
		return Math.max(0, scrollView ? scrollView.availableWidth : 0)
	}
	function parameterTableColumnUnit() {
		var columns = parameterTableColumns().length
		var available = Math.max(0, (scrollView ? scrollView.availableWidth : 0) - 36 - columns)
		return available / (3.9 + columns)
	}
	function parameterTableMetadataWidth(key) {
		var weights = {name: 1.05, id: 0.9, kind: 0.8, connected: 1.15}
		return parameterTableColumnUnit() * (weights[key] || 1)
	}
	function parameterTableNumericColumnWidth() {
		return parameterTableColumnUnit()
	}
	function toggleParameterTableSelection(id, checked) {
		var next = ({})
		for (var key in selection) if (selection[key]) next[key] = true
		if (checked) next[id] = true
		else delete next[id]
		selection = next
	}
	function selectedParameterTableRows() {
		return allRows.filter(function(row) { return !!selection[row.id] })
	}
	function selectedParameterBulkKeys() {
		var rows = selectedParameterTableRows()
		if (!rows.length) return []
		return rows[0].editable.filter(function(parameter) {
			return parameter.editable !== false && rows.every(function(row) {
				return row.editable.some(function(candidate) {
					return candidate.key === parameter.key && candidate.editable !== false
				})
			})
		}).map(function(parameter) { return parameter.key })
	}
	function applyParameterBulk(key, operation, amount) {
		var rows = selectedParameterTableRows(), edits = [], error = ""
		if (!rows.length || !isFinite(amount)) error = "Select components and enter a valid numeric change."
		for (var i = 0; !error && i < rows.length; i++) {
			var row = rows[i], found = row.editable.find(function(parameter) { return parameter.key === key })
			if (!found || found.editable === false) { error = "The selected components do not share an editable version of this parameter."; break }
			var current = Number(found.value), value = operation === "Increase by %" ? current * (1 + amount / 100) : (operation === "Add value" ? current + amount : amount)
			if (!isFinite(value) || (value < 0 && key !== "susceptanceS") || value > 1e12 ||
				((key.endsWith("Ohm") || key.endsWith("H") || key === "ratioAbs" || (row.kind === "ssn-rlc" && key === "capacitanceF")) && value <= 0)) {
				error = "The preview contains a value outside the supported range for " + row.name + "."; break
			}
			edits.push({kind:row.kind, id:row.id, key:key, value:value})
		}
		if (error) { bulkError = error; return false }
		if (!controller.setComponentValues(edits)) { bulkError = "The change was rejected. Check component support and parameter ranges."; return false }
		bulkError = ""
		return true
	}
}
