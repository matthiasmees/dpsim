.pragma library

function parameterTableCategory(kind) {
	var value = String(kind || "").toLowerCase();
	if (value.indexOf("bus") >= 0)
		return 0;
	if (value.indexOf("transformer") >= 0)
		return 1;
	if (value.indexOf("line") >= 0 || value.indexOf("rlc") >= 0 || ["resistor", "series-resistor", "inductor", "ssn-inductor", "capacitor", "ssn-capacitor", "shunt"].includes(value))
		return 2;
	if (value.indexOf("load") >= 0)
		return 3;
	if (value.indexOf("generator") >= 0 || value === "source")
		return 4;
	if (["converter", "gfm", "gfl", "vsi", "mmc", "hvdc"].some(function (part) {
		return value.indexOf(part) >= 0;
	}))
		return 5;
	if (value.indexOf("switch") >= 0)
		return 6;
	return 7;
}
function parameterTableKind(item, listKey) {
	if (item.kind)
		return String(item.kind);
	if (item.modelKind === "ssn-mmc") return "ssn-mmc";
	if (listKey === "dcBuses") return "dc-bus";
	if (listKey === "dcLines") return "dc-line";
	if (listKey === "hvdcConverters") return "ssn-mmc";
	if (listKey.indexOf("Transformer") >= 0 || listKey.indexOf("transformer") >= 0)
		return "transformer";
	if (listKey.indexOf("Line") >= 0 || listKey === "lines")
		return "line";
	if (listKey.indexOf("Load") >= 0 || listKey === "loads")
		return "load";
	if (listKey === "generators")
		return item.modelKind || "source";
	if (listKey === "shunts")
		return "shunt";
	if (listKey === "switches")
		return "switch";
	return "bus";
}
function parameterBusDisplayName(id, config) {
	var buses = config.buses && config.buses.length ? config.buses : (config.layoutBuses || []);
	for (var i = 0; i < buses.length; i++)
		if (String(buses[i].id || "") === String(id || ""))
			return String(buses[i].displayName || buses[i].name || ("Bus " + (i + 1)));
	return String(id || "");
}
function parameterModelLabel(kind, registryLabel) {
	if (registryLabel)
		return registryLabel;
	return String(kind || "Other").replace(/-/g, " ").replace(/\\b\\w/g, function (letter) {
		return letter.toUpperCase();
	});
}
function parameterDisplayName(kind, item, index, config, registryLabel) {
	var id = String(item.id || ""), chosen = String(item.title || item.displayName || item.name || "");
	if (chosen && chosen !== id && !/^[0-9a-f-]{30,}$/i.test(chosen))
		return chosen;
	var bus = parameterBusDisplayName(item.bus || item.from, config);
	var otherBus = parameterBusDisplayName(item.to, config);
	if (kind.indexOf("bus") >= 0)
		return "Bus " + (index + 1);
	if (kind.indexOf("line") >= 0 || kind.indexOf("rlc") >= 0)
		return "Line " + bus + "–" + otherBus;
	if (kind.indexOf("transformer") >= 0)
		return "Transformer " + bus + "–" + otherBus;
	if (kind.indexOf("load") >= 0)
		return "Load @ " + bus;
	if (kind.indexOf("generator") >= 0 || kind === "source")
		return "Generator @ " + bus;
	if (kind.indexOf("switch") >= 0)
		return "Switch " + bus + "–" + otherBus;
	if (kind.indexOf("capacitor") >= 0)
		return "Capacitor @ " + bus;
	if (kind.indexOf("inductor") >= 0)
		return "Inductor @ " + bus;
	if (kind.indexOf("resistor") >= 0)
		return "Resistor · " + (bus && otherBus ? bus + "–" + otherBus : bus);
	if (kind.indexOf("network-injection") >= 0)
		return "Grid source";
	return parameterModelLabel(kind, registryLabel) + " " + (index + 1);
}
function parameterValueLabel(key) {
	var known = {
		id: "Component ID",
		bus: "Connected bus",
		from: "From bus",
		to: "To bus",
		name: "Name",
		sourceVoltageKv: "Source voltage · kV",
		sourceResistanceOhm: "Source resistance · Ω",
		activePowerW: "Active power · W",
		activePowerKw: "Active power · kW",
		activePowerMw: "Active power · MW",
		activePowerSetpointW: "Active power setpoint · W",
		reactivePowerSetpointVar: "Reactive power setpoint · var",
		reactivePowerVar: "Reactive power · var",
		reactivePowerKvar: "Reactive power · kvar",
		reactivePowerMvar: "Reactive power · Mvar",
		voltageV: "Voltage · V",
		nominalVoltagePrimaryV: "Primary voltage · V",
		nominalVoltageSecondaryV: "Secondary voltage · V",
		nominalVoltageV: "Nominal voltage · V",
		voltageSetpointV: "Voltage setpoint · V",
		dcVoltageSetpointV: "DC voltage setpoint · V",
		targetUdcV: "DC voltage setpoint · V",
		ratedPowerVA: "Rated apparent power · VA",
		ratedPowerKVA: "Rated apparent power · kVA",
		ratedPowerMVA: "Rated apparent power · MVA",
		resistanceOhm: "Resistance · Ω",
		inductanceH: "Inductance · H",
		capacitanceF: "Capacitance · F",
		conductanceS: "Conductance · S",
		susceptanceS: "Susceptance · S",
		filterInductanceH: "Filter inductance · H",
		filterCapacitanceF: "Filter capacitance · F",
		filterResistanceOhm: "Filter resistance · Ω",
		couplingResistanceOhm: "Coupling resistance · Ω",
		nominalAngularFrequencyRadPerS: "Nominal angular frequency · rad/s",
		virtualInertiaS: "Virtual inertia · s",
		dampingCoefficient: "Damping coefficient",
		voltageDroopGain: "Voltage droop gain",
		reactiveIntegralGain: "Reactive integral gain",
		voltageControllerKp: "Voltage controller Kp",
		voltageControllerKi: "Voltage controller Ki",
		currentControllerKp: "Current controller Kp",
		currentControllerKi: "Current controller Ki",
		activeDampingGain: "Active damping gain",
		powerFilterCutoffHz: "Power filter cutoff · Hz",
		delayBandwidthHz: "Delay bandwidth · Hz",
		virtualResistanceOhm: "Virtual resistance · Ω",
		virtualReactanceOhm: "Virtual reactance · Ω",
		gridCurrentFeedforward: "Grid current feedforward",
		reactivePowerDroopGain: "Reactive power droop gain",
		reactiveDroopCutoffRadPerS: "Reactive droop cutoff · rad/s",
		ratioAbs: "Turns ratio",
		phaseShiftRad: "Phase shift · rad",
		inertiaSeconds: "Inertia · s",
		virtualInertia: "Virtual inertia · s",
		activePowerSetpointW: "Active power setpoint · W",
		activePowerSetpointKw: "Active power setpoint · kW",
		activePowerSetpointMw: "Active power setpoint · MW",
		reactivePowerSetpointVar: "Reactive power setpoint · var",
		reactivePowerSetpointKvar: "Reactive power setpoint · kvar",
		reactivePowerSetpointMvar: "Reactive power setpoint · Mvar",
		voltageSetpointV: "Voltage setpoint · V",
		reactanceOhm: "Reactance · Ω",
		reactancePu: "Reactance · pu",
		reactanceXOhm: "Reactance · Ω",
		impedanceOhm: "Impedance · Ω",
		openResistanceOhm: "Open resistance · Ω",
		closedResistanceOhm: "Closed resistance · Ω",
		noLoadCurrentPu: "No-load current · pu",
		noLoadLossPu: "No-load loss · pu",
		resistancePu: "Resistance · pu",
		statorResistancePu: "Stator resistance · pu",
		dampingPu: "Damping · pu",
		dampingCoefficient: "Damping coefficient",
		transientReactancePu: "Transient reactance · pu",
		xdPu: "d-axis synchronous reactance · pu",
		xqPu: "q-axis synchronous reactance · pu",
		x0Pu: "Zero-sequence reactance · pu",
		xdTransientPu: "d-axis transient reactance · pu",
		xqTransientPu: "q-axis transient reactance · pu",
		xdSubtransientPu: "d-axis subtransient reactance · pu",
		xqSubtransientPu: "q-axis subtransient reactance · pu",
		td0TransientSeconds: "d-axis open-circuit transient time constant · s",
		tq0TransientSeconds: "q-axis open-circuit transient time constant · s",
		td0SubtransientSeconds: "d-axis open-circuit subtransient time constant · s",
		tq0SubtransientSeconds: "q-axis open-circuit subtransient time constant · s",
		poleNumber: "Pole count",
		polePairs: "Pole pairs",
		nominalFieldCurrentA: "Nominal field current · A",
		leakageInductancePu: "Leakage inductance · pu",
		kneeCurrentA: "Saturation knee current · A",
		saturationCurrentA: "Saturation current · A",
		saturationInductanceH: "Saturated inductance · H",
		voltageDroopGain: "Voltage droop gain",
		reactiveIntegralGain: "Reactive integral gain",
		reactivePowerDroopGain: "Reactive power droop gain",
		reactiveDroopCutoffHz: "Reactive droop cutoff · Hz",
		pllKp: "PLL proportional gain",
		pllKi: "PLL integral gain",
		powerFilterCutoffHz: "Power filter cutoff · Hz",
		powerKp: "Power-loop proportional gain",
		powerKi: "Power-loop integral gain",
		currentKp: "Current-loop proportional gain",
		currentKi: "Current-loop integral gain",
		filterInductanceH: "Filter inductance · H",
		filterCapacitanceF: "Filter capacitance · F",
		filterResistanceOhm: "Filter resistance · Ω",
		couplingResistanceOhm: "Coupling resistance · Ω",
		statorResistanceOhm: "Stator resistance · Ω",
		rotorResistanceOhm: "Rotor resistance · Ω",
		statorInductanceH: "Stator inductance · H",
		rotorInductanceH: "Rotor inductance · H",
		mutualInductanceH: "Mutual inductance · H",
		rotorInertiaKgM2: "Rotor inertia · kg·m²",
		mechanicalDampingNmS: "Mechanical damping · N·m·s"
	};
	if (known[key])
		return known[key];
	return String(key || "Parameter").replace(/([A-Z])/g, " $1").replace(/^./, function (first) {
		return first.toUpperCase();
	});
}
function parameterTableDisplayValue(value) {
	var number = Number(value);
	if (!isFinite(number) || number === 0)
		return String(value);
	return Number(number.toPrecision(5)).toString();
}

function componentParameterAllowsNegative(key) {
	return ["susceptanceS", "phaseShiftRad", "activePowerW",
		"activePowerKw", "activePowerMw", "reactivePowerVar",
		"reactivePowerKvar", "reactivePowerMvar"].indexOf(String(key)) >= 0;
}

function buildRows(configuration, options) {
	var config = configuration, rows = [], seen = ({}), keys = ["buses", "dcBuses", "extraBuses", "layoutBuses", "emt3Components", "baseComponents", "lines", "dcLines", "extraLines", "transformers", "extraTransformers", "loads", "extraLoads", "generators", "hvdcConverters", "shunts", "switches"];
	var templateId = String(options.templateId || "");
	var modelLabels = Object.create(null);
	function modelLabel(kind) {
		if (modelLabels[kind] === undefined)
			modelLabels[kind] = options.modelLabel ? options.modelLabel(kind) : "";
		return parameterModelLabel(kind, modelLabels[kind]);
	}
	if (options.genericCxx) {
		var topology = config.genericTopology || {};
		config = Object.assign({}, config, {
			buses: topology.buses || [],
			baseComponents: topology.components || []
		});
		// The previous benchmark configuration may remain in memory while a
		// C++ example's native topology is discovered. Only show rows from the
		// selected C++ topology in its parameter overview.
		keys = ["buses", "baseComponents"];
	}
	for (var k = 0; k < keys.length; k++) {
		var listKey = keys[k], items = config[listKey] || [];
		// IEEE9 uses layoutBuses and baseComponents as its canonical network.
		// Older saved projects can still contain the two-bus seed's `buses`
		// and `lines` entries, so keep those placeholders out of the overview.
		if (templateId === "ieee9-pf" && (listKey === "buses" || listKey === "lines"))
			continue;
		for (var i = 0; i < items.length; i++) {
			var item = items[i] || {}, id = String(item.id || "");
			if (listKey === "generators" && item.modelKind === "ssn-mmc") {
				var converter = (config.hvdcConverters || []).find(function(candidate) { return candidate.id === item.id }) || {};
				var controls = converter.controls || {};
				var converterBuses = (converter.dcTerminals || []).map(function(terminal) { return terminal.bus }).filter(function(bus) { return !!bus })
				item = Object.assign({}, item, {
					kind: "ssn-mmc", from: converter.acBus || item.bus || "",
					to: converterBuses.join(" ↔ ")
				});
				if (controls.pPccControl === "udc")
					item.dcVoltageSetpointV = controls.targetUdcV;
			}
			if (!id)
				continue;
			var kind = parameterTableKind(item, listKey);
			// A topology can expose the same component through both its model
			// collection and its canvas collection. Treat IDs case-insensitively
			// within a component kind so casing differences do not create extra rows.
			var identity = kind.toLowerCase() + ":" + id.toLowerCase();
			if (seen[identity])
				continue;
			seen[identity] = true;
			// Component schemas have evolved over time: some keep model values at
			// the top level, others under `parameters`, `modelParameters`, or
			// `controls`. Merge these sources instead of choosing one and silently
			// dropping the rest from the overview.
			var parameters = Object.assign({}, item.parameters || {}, item);
			// Model-specific parameters are nested in the case schema, but belong
			// in the same row of the overview so users can inspect each component
			// without opening a different editor.
			var modelParameters = item.modelParameters || {};
			for (var modelKey in modelParameters)
				if (parameters[modelKey] === undefined) parameters[modelKey] = modelParameters[modelKey];
			var controlParameters = item.controls || {};
			for (var controlKey in controlParameters)
				if (parameters[controlKey] === undefined) parameters[controlKey] = controlParameters[controlKey];
			if (kind === "ssn-mmc" && controlParameters.pPccControl === "udc" &&
				controlParameters.targetUdcV !== undefined)
				parameters.dcVoltageSetpointV = controlParameters.targetUdcV;
			var connected = item.bus || item.busId || item.from || "";
			if (item.to && listKey !== "hvdcConverters")
				connected = connected ? connected + " ↔ " + item.to : item.to;
			if (item.connections && item.connections.length)
				connected = item.connections.filter(function (bus) {
					return !!bus;
				}).join(" ↔ ");
			connected = String(connected).split(" ↔ ").filter(function (bus) {
				return !!bus;
			}).map(function (bus) {
				return parameterBusDisplayName(bus, config);
			}).join(" ↔ ");
			var editable = [];
			var importedCxx = options.genericCxx && listKey === "baseComponents";
			for (var key in parameters) {
				var val = parameters[key];
				if ((typeof val !== "number" && !(importedCxx && typeof val === "string")) || ["x", "y", "rotation"].includes(key))
					continue;
				if (importedCxx) {
					editable.push({
						key: key,
						value: val,
						label: parameterValueLabel(key),
						displayLabel: parameterValueLabel(key),
						displayValue: String(val),
						displayFactor: 1,
						editable: false
					});
					continue;
				}
				if (options.isDisplayable && options.isDisplayable(id, key, kind, listKey)) {
					var label = parameterValueLabel(key);
					editable.push({
						key: key,
						value: val,
						label: label,
						displayLabel: label,
						displayValue: parameterTableDisplayValue(val),
						displayFactor: 1,
						editable: !!(options.isEditable && options.isEditable(id, key, kind, listKey))
					});
				}
			}
			rows.push({
				id: id,
				name: parameterDisplayName(kind, item, i, config, modelLabel(kind)),
				connected: String(connected),
				kind: kind,
				modelLabel: importedCxx ? (item.modelType || modelLabel(kind)) : modelLabel(kind),
				category: parameterTableCategory(kind),
				editable: editable,
				listKey: listKey
			});
		}
	}
	return rows;
}
