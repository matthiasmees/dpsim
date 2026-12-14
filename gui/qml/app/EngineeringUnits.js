.pragma library

var parameterUnits = {
	activePowerW: {unit: "W", prefixes: ["µ", "m", "", "k", "M", "G"], exponents: [-6, -3, 0, 3, 6, 9]},
	reactivePowerVar: {unit: "var", prefixes: ["µ", "m", "", "k", "M", "G"], exponents: [-6, -3, 0, 3, 6, 9]},
	voltageV: {unit: "V", prefixes: ["µ", "m", "", "k", "M"], exponents: [-6, -3, 0, 3, 6]},
	voltageSetpointV: {unit: "V", prefixes: ["µ", "m", "", "k", "M"], exponents: [-6, -3, 0, 3, 6]},
	nominalVoltagePrimaryV: {unit: "V", prefixes: ["µ", "m", "", "k", "M"], exponents: [-6, -3, 0, 3, 6]},
	nominalVoltageSecondaryV: {unit: "V", prefixes: ["µ", "m", "", "k", "M"], exponents: [-6, -3, 0, 3, 6]},
	ratedApparentPowerVA: {unit: "VA", prefixes: ["µ", "m", "", "k", "M", "G"], exponents: [-6, -3, 0, 3, 6, 9]},
	ratedPowerVA: {unit: "VA", prefixes: ["µ", "m", "", "k", "M", "G"], exponents: [-6, -3, 0, 3, 6, 9]},
	activePowerSetpointW: {unit: "W", prefixes: ["µ", "m", "", "k", "M", "G"], exponents: [-6, -3, 0, 3, 6, 9]},
	resistanceOhm: {unit: "Ω", prefixes: ["µ", "m", "", "k", "M", "G"], exponents: [-6, -3, 0, 3, 6, 9]},
	inductanceH: {unit: "H", prefixes: ["p", "n", "µ", "m", "", "k"], exponents: [-12, -9, -6, -3, 0, 3]},
	capacitanceF: {unit: "F", prefixes: ["p", "n", "µ", "m", "", "k"], exponents: [-12, -9, -6, -3, 0, 3]},
	td0TransientSeconds: {unit: "s", prefixes: ["µ", "m", "", "k"], exponents: [-6, -3, 0, 3]},
	tq0TransientSeconds: {unit: "s", prefixes: ["µ", "m", "", "k"], exponents: [-6, -3, 0, 3]}
}

var prefixExponents = {"G": 9, "M": 6, "k": 3, "m": -3, "µ": -6, "μ": -6, "n": -9, "p": -12}
var supportedBaseUnits = ["var", "VA", "Hz", "Ω", "W", "V", "A", "H", "F", "s", "S"]

function parameterView(key, value, label) {
	if (!isFinite(value))
		return null
	var spec = parameterUnits[key]
	if (!spec)
		return null
	var exponent = 0
	if (value !== 0) {
		var order = Math.floor(Math.log(Math.abs(value)) / Math.LN10 / 3) * 3
		var minimum = spec.exponents[0], maximum = spec.exponents[spec.exponents.length - 1]
		exponent = Math.max(minimum, Math.min(maximum, order))
	}
	var prefixIndex = spec.exponents.indexOf(exponent)
	var factor = Math.pow(10, -exponent)
	var shown = value * factor
	var text = Number(shown.toPrecision(5)).toString()
	var suffix = spec.prefixes[prefixIndex] + spec.unit
	var labelPrefix = label.replace(/\s*·\s*[^·]+$/, "")
	return {value: text, factor: factor, label: labelPrefix + " · " + suffix}
}

function parseUnit(unit) {
	var suffix = ""
	var normalized = String(unit || "").trim()
	if (/\s+rms$/i.test(normalized)) {
		suffix = normalized.slice(normalized.lastIndexOf(" "))
		normalized = normalized.slice(0, normalized.lastIndexOf(" "))
	}
	for (var i = 0; i < supportedBaseUnits.length; i++) {
		var base = supportedBaseUnits[i]
		if (normalized === base)
			return {base: base, exponent: 0, suffix: suffix}
		for (var prefix in prefixExponents) {
			if (normalized === prefix + base)
				return {base: base, exponent: prefixExponents[prefix], suffix: suffix}
		}
	}
	return null
}

function unitPrefix(exponent) {
	for (var prefix in prefixExponents)
		if (prefixExponents[prefix] === exponent)
			return prefix
	return ""
}

function plotScale(values, unit, overlays) {
	var parsed = parseUnit(unit)
	if (!parsed)
		return {factor: 1, unit: String(unit || "")}
	var maxBaseMagnitude = 0
	function scan(samples) {
		for (var i = 0; i < samples.length; i++) {
			var value = Number(samples[i])
			if (isFinite(value))
				maxBaseMagnitude = Math.max(maxBaseMagnitude, Math.abs(value * Math.pow(10, parsed.exponent)))
		}
	}
	scan(values || [])
	for (var overlayIndex = 0; overlayIndex < (overlays || []).length; overlayIndex++)
		scan(overlays[overlayIndex].values || [])
	var targetExponent = parsed.exponent
	if (maxBaseMagnitude > 0) {
		var order = Math.floor(Math.log(maxBaseMagnitude) / Math.LN10 / 3) * 3
		var available = [-12, -9, -6, -3, 0, 3, 6, 9]
		targetExponent = Math.max(available[0], Math.min(available[available.length - 1], order))
	}
	return {
		factor: Math.pow(10, parsed.exponent - targetExponent),
		unit: unitPrefix(targetExponent) + parsed.base + parsed.suffix
	}
}
