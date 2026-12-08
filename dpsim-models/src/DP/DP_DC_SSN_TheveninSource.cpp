// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/DP/DP_DC_SSN_TheveninSource.h>

#include <cmath>
#include <stdexcept>

using namespace CPS;

DP::DC::SSN::TheveninSource::TheveninSource(String uid, String name,
                                            Logger::Level logLevel)
    : DP::Ph1::MixedVTypeVariableSSNComp(uid, name, 1, 0, logLevel) {
  mPhaseType = PhaseType::DC;
  DP::Ph1::MixedVTypeVariableSSNComp::setParameters(
      Matrix::Zero(1, 1), Matrix::Zero(1, 2), Matrix::Zero(2, 1),
      Matrix::Zero(2, 2), Matrix::Zero(1, 1), Matrix::Zero(2, 1));
}

SimPowerComp<Complex>::Ptr DP::DC::SSN::TheveninSource::clone(String name) {
  auto copy = SharedFactory<TheveninSource>::make(name, mLogLevel);
  copy->setParameters(mVoltageReference, mSeriesResistance);
  return copy;
}

void DP::DC::SSN::TheveninSource::setParameters(Real voltageReference,
                                                Real seriesResistanceOhm) {
  if (!std::isfinite(voltageReference) || voltageReference <= 0.0 ||
      !std::isfinite(seriesResistanceOhm) || seriesResistanceOhm <= 0.0)
    throw std::invalid_argument(
        "DC SSN Thevenin source requires positive finite voltage and "
        "resistance.");

  mVoltageReference = voltageReference;
  mSeriesResistance = seriesResistanceOhm;
  mConfigured = true;
  const Real conductance = 1.0 / seriesResistanceOhm;
  Matrix a = Matrix::Zero(1, 1), b = Matrix::Zero(1, 2), c = Matrix::Zero(2, 1),
         d = Matrix::Zero(2, 2);
  c(0, 0) = -conductance;
  d(0, 0) = conductance;
  d(1, 1) = conductance;
  DP::Ph1::MixedVTypeVariableSSNComp::setParameters(
      a, b, c, d, Matrix::Zero(1, 1), Matrix::Zero(2, 1));
}

void DP::DC::SSN::TheveninSource::setVoltageReference(Real voltageReference) {
  if (!mConfigured)
    throw std::logic_error("Configure the DP DC SSN source before use.");
  if (!std::isfinite(voltageReference) || voltageReference <= 0.0)
    throw std::invalid_argument(
        "DP DC SSN source reference voltage must be positive and finite.");

  mVoltageReference = voltageReference;
  if ((**mX).rows() == 1 && (**mX).cols() == 1)
    (**mX)(0, 0) = voltageReference;
}

void DP::DC::SSN::TheveninSource::initializeFromNodesAndTerminals(Real) {
  if (!mConfigured)
    throw std::logic_error("Configure the DP DC SSN source before use.");

  const MatrixComp initialInput = buildInitialInputFromNodes(0.0);
  **mX = Matrix::Constant(1, 1, mVoltageReference);
  **mIntfVoltage = initialInput;
  recomputeDiscreteModel();
  const Matrix packedInput = packComplex(initialInput(0, 0));
  (**mIntfCurrent)(0, 0) = unpackComplex(mC * (**mX) + mD * packedInput + mF);
}
