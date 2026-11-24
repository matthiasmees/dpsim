# Network benchmark data

`ieee39.json` and `ieee118.json` are engineering-unit conversions of the
MATPOWER `case39` and `case118` power-flow cases:

- [MATPOWER case39.m](https://github.com/MATPOWER/matpower/blob/master/data/case39.m)
- [MATPOWER case118.m](https://github.com/MATPOWER/matpower/blob/master/data/case118.m)

MATPOWER documents that individual case-file data may have provenance and
terms distinct from the MATPOWER software license. The case 39 source cites
the New England 39-bus system studies by Bills et al. and Pai, plus the
additional 39-bus data in the MATPOWER file notes. The case 118 data is the
IEEE 118-bus test case. These JSON files preserve the case topology and
power-flow values while converting per-unit branch impedances, transformer
taps, loads, and generator setpoints to DPsim's SI input fields. Coordinates
are generated for canvas display and are not source-model data.

`test-cim.xml` is a small RDF/XML fixture for checking CIM network import. It
contains two connectivity nodes, a reference machine, one AC line, and one
load.
