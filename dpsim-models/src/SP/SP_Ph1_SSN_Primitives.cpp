// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/SP/SP_Ph1_SSN_Primitives.h>

using namespace CPS;

namespace {
void requirePositiveFinite(Real value, const char *description) {
  if (!Math::isFinite(value) || value <= std::numeric_limits<Real>::epsilon())
    throw std::invalid_argument(std::string(description) +
                                " must be finite and greater than zero.");
}
} // namespace

SP::Ph1::SSN::TheveninSource::TheveninSource(String uid, String name,
                                             Logger::Level logLevel)
    : SSNTypeV2T(uid, name, logLevel),
      mVoltageReference(mAttributes->create<Complex>("V_ref")),
      mSeriesResistance(mAttributes->create<Real>("R")) {
  **mVoltageReference = Complex(0.0, 0.0);
  **mSeriesResistance = 0.0;
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::TheveninSource::clone(String name) {
  auto copy = SharedFactory<TheveninSource>::make(name, mLogLevel);
  copy->setParameters(**mVoltageReference, **mSeriesResistance);
  return copy;
}

void SP::Ph1::SSN::TheveninSource::setParameters(Complex voltageReference,
                                                 Real seriesResistanceOhm) {
  if (!Math::isFinite(voltageReference) ||
      !Math::isFinite(seriesResistanceOhm) ||
      seriesResistanceOhm <= std::numeric_limits<Real>::epsilon())
    throw std::invalid_argument(
        "SP SSN Thevenin source requires a finite voltage and positive "
        "series resistance.");

  MatrixComp a(0, 0), b(0, 1), c(1, 0), d(1, 1), e(0, 1), f(1, 1);
  d(0, 0) = 1.0 / seriesResistanceOhm;
  f(0, 0) = -voltageReference / seriesResistanceOhm;
  SSNTypeV2T::setParameters(a, b, c, d, e, f);
  **mVoltageReference = voltageReference;
  **mSeriesResistance = seriesResistanceOhm;
}

Complex SP::Ph1::SSN::TheveninSource::currentAt(Complex terminalVoltage,
                                                Real omega) {
  return SSNTypeV2T::currentAt(terminalVoltage, omega);
}

SP::Ph1::SSN::CurrentSource::CurrentSource(String uid, String name,
                                           Logger::Level logLevel)
    : SSNTypeV2T(uid, name, logLevel),
      mCurrentReference(mAttributes->create<Complex>("I_ref")) {
  **mCurrentReference = Complex(0.0, 0.0);
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::CurrentSource::clone(String name) {
  auto copy = SharedFactory<CurrentSource>::make(name, mLogLevel);
  copy->setParameters(**mCurrentReference);
  return copy;
}

void SP::Ph1::SSN::CurrentSource::setParameters(Complex currentReference) {
  if (!Math::isFinite(currentReference))
    throw std::invalid_argument("SP SSN source current must be finite.");

  MatrixComp a(0, 0), b(0, 1), c(1, 0), d(1, 1), e(0, 1), f(1, 1);
  d(0, 0) = Complex(0.0, 0.0);
  f(0, 0) = currentReference;
  SSNTypeV2T::setParameters(a, b, c, d, e, f);
  **mCurrentReference = currentReference;
}

Complex SP::Ph1::SSN::CurrentSource::currentAt(Complex terminalVoltage,
                                               Real omega) {
  return SSNTypeV2T::currentAt(terminalVoltage, omega);
}

SP::Ph1::SSN::PQInjection::PQInjection(String uid, String name,
                                       Logger::Level logLevel)
    : SSNTypeV2T(uid, name, logLevel),
      mActivePower(mAttributes->create<Real>("P")),
      mReactivePower(mAttributes->create<Real>("Q")),
      mNominalVoltage(mAttributes->create<Complex>("V_nom")),
      mCurrentReference(mAttributes->create<Complex>("I_ref")) {
  **mActivePower = 0.0;
  **mReactivePower = 0.0;
  **mNominalVoltage = Complex(1.0, 0.0);
  **mCurrentReference = Complex(0.0, 0.0);
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::PQInjection::clone(String name) {
  auto copy = SharedFactory<PQInjection>::make(name, mLogLevel);
  copy->setParameters(**mActivePower, **mReactivePower, **mNominalVoltage);
  return copy;
}

void SP::Ph1::SSN::PQInjection::setParameters(Real activePowerW,
                                              Real reactivePowerVar,
                                              Complex nominalVoltage) {
  if (!Math::isFinite(activePowerW) || !Math::isFinite(reactivePowerVar) ||
      !Math::isFinite(nominalVoltage) ||
      std::abs(nominalVoltage) <= std::numeric_limits<Real>::epsilon())
    throw std::invalid_argument(
        "SP SSN P/Q injection requires finite powers and a nonzero finite "
        "nominal voltage.");

  const Complex apparentPower(activePowerW, reactivePowerVar);
  // The terminal current follows the passive component direction from
  // terminal 0 to terminal 1. Negate the generator current so positive P/Q
  // denote injection into the connected bus.
  const Complex currentReference = -std::conj(apparentPower / nominalVoltage);
  if (!Math::isFinite(currentReference))
    throw std::invalid_argument(
        "SP SSN P/Q injection produces a non-finite current.");

  MatrixComp a(0, 0), b(0, 1), c(1, 0), d(1, 1), e(0, 1), f(1, 1);
  d(0, 0) = Complex(0.0, 0.0);
  f(0, 0) = currentReference;
  SSNTypeV2T::setParameters(a, b, c, d, e, f);
  **mActivePower = activePowerW;
  **mReactivePower = reactivePowerVar;
  **mNominalVoltage = nominalVoltage;
  **mCurrentReference = currentReference;
}

Complex SP::Ph1::SSN::PQInjection::currentAt(Complex terminalVoltage,
                                             Real omega) {
  return SSNTypeV2T::currentAt(terminalVoltage, omega);
}

SP::Ph1::SSN::SynchronGenerator::SynchronGenerator(String uid, String name,
                                                   Logger::Level logLevel)
    : SSNTypeV2T(uid, name, logLevel),
      mActivePower(mAttributes->create<Real>("P")),
      mReactivePower(mAttributes->create<Real>("Q")),
      mNominalVoltage(mAttributes->create<Complex>("V_nom")),
      mCurrentReference(mAttributes->create<Complex>("I_ref")) {
  **mActivePower = 0.0;
  **mReactivePower = 0.0;
  **mNominalVoltage = Complex(1.0, 0.0);
  **mCurrentReference = Complex(0.0, 0.0);
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::SynchronGenerator::clone(String name) {
  auto copy = SharedFactory<SynchronGenerator>::make(name, mLogLevel);
  copy->setParameters(**mActivePower, **mReactivePower, **mNominalVoltage);
  return copy;
}

void SP::Ph1::SSN::SynchronGenerator::setParameters(Real activePowerW,
                                                    Real reactivePowerVar,
                                                    Complex nominalVoltage) {
  if (!Math::isFinite(activePowerW) || !Math::isFinite(reactivePowerVar) ||
      !Math::isFinite(nominalVoltage) ||
      std::abs(nominalVoltage) <= std::numeric_limits<Real>::epsilon())
    throw std::invalid_argument(
        "SP SSN synchronous generator requires finite powers and a nonzero "
        "finite nominal voltage.");

  const Complex currentReference =
      -std::conj(Complex(activePowerW, reactivePowerVar) / nominalVoltage);
  if (!Math::isFinite(currentReference))
    throw std::invalid_argument(
        "SP SSN synchronous generator produces a non-finite current.");

  MatrixComp a(0, 0), b(0, 1), c(1, 0), d(1, 1), e(0, 1), f(1, 1);
  d(0, 0) = Complex(0.0, 0.0);
  f(0, 0) = currentReference;
  SSNTypeV2T::setParameters(a, b, c, d, e, f);
  **mActivePower = activePowerW;
  **mReactivePower = reactivePowerVar;
  **mNominalVoltage = nominalVoltage;
  **mCurrentReference = currentReference;
}

Complex SP::Ph1::SSN::SynchronGenerator::currentAt(Complex terminalVoltage,
                                                   Real omega) {
  return SSNTypeV2T::currentAt(terminalVoltage, omega);
}

SP::Ph1::SSN::Resistor::Resistor(String uid, String name,
                                 Logger::Level logLevel)
    : SSNTypeV2T(uid, name, logLevel),
      mResistance(mAttributes->create<Real>("R")) {}

void SP::Ph1::SSN::Resistor::setParameters(Real resistanceOhm) {
  requirePositiveFinite(resistanceOhm, "Resistance");
  **mResistance = resistanceOhm;
  MatrixComp emptyA(0, 0), emptyB(0, 1), emptyC(1, 0),
      conductance = MatrixComp::Constant(1, 1, 1. / resistanceOhm);
  SSNTypeV2T::setParameters(emptyA, emptyB, emptyC, conductance);
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::Resistor::clone(String name) {
  auto copy = SharedFactory<Resistor>::make(name, mLogLevel);
  copy->setParameters(**mResistance);
  return copy;
}

SP::Ph1::SSN::Inductor::Inductor(String uid, String name,
                                 Logger::Level logLevel)
    : SSNTypeV2T(uid, name, logLevel),
      mInductance(mAttributes->create<Real>("L")) {}

void SP::Ph1::SSN::Inductor::setParameters(Real inductanceHenry) {
  requirePositiveFinite(inductanceHenry, "Inductance");
  **mInductance = inductanceHenry;
  MatrixComp a = MatrixComp::Zero(1, 1);
  MatrixComp b = MatrixComp::Constant(1, 1, 1. / inductanceHenry);
  MatrixComp c = MatrixComp::Ones(1, 1), d = MatrixComp::Zero(1, 1);
  SSNTypeV2T::setParameters(a, b, c, d);
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::Inductor::clone(String name) {
  auto copy = SharedFactory<Inductor>::make(name, mLogLevel);
  copy->setParameters(**mInductance);
  return copy;
}

SP::Ph1::SSN::Capacitor::Capacitor(String uid, String name,
                                   Logger::Level logLevel)
    : SSNTypeI2T(uid, name, logLevel),
      mCapacitance(mAttributes->create<Real>("C")) {}

void SP::Ph1::SSN::Capacitor::setParameters(Real capacitanceFarad) {
  requirePositiveFinite(capacitanceFarad, "Capacitance");
  **mCapacitance = capacitanceFarad;
  MatrixComp a = MatrixComp::Zero(1, 1);
  MatrixComp b = MatrixComp::Constant(1, 1, 1. / capacitanceFarad);
  MatrixComp c = MatrixComp::Ones(1, 1), d = MatrixComp::Zero(1, 1);
  SSNTypeI2T::setParameters(a, b, c, d);
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::Capacitor::clone(String name) {
  auto copy = SharedFactory<Capacitor>::make(name, mLogLevel);
  copy->setParameters(**mCapacitance);
  return copy;
}

SP::Ph1::SSN::Switch::Switch(String uid, String name, Logger::Level logLevel)
    : SSNTypeV2T(uid, name, logLevel), Base::Ph1::Switch(mAttributes) {}

void SP::Ph1::SSN::Switch::setParameters(Real openResistance,
                                         Real closedResistance, Bool closed) {
  requirePositiveFinite(openResistance, "Open switch resistance");
  requirePositiveFinite(closedResistance, "Closed switch resistance");
  Base::Ph1::Switch::setParameters(openResistance, closedResistance, closed);
  applyState();
}

void SP::Ph1::SSN::Switch::openSwitch() {
  Base::Ph1::Switch::openSwitch();
  applyState();
}

void SP::Ph1::SSN::Switch::closeSwitch() {
  Base::Ph1::Switch::closeSwitch();
  applyState();
}

void SP::Ph1::SSN::Switch::applyState() {
  const Real resistance = **mIsClosed ? **mClosedResistance : **mOpenResistance;
  MatrixComp emptyA(0, 0), emptyB(0, 1), emptyC(1, 0),
      conductance = MatrixComp::Constant(1, 1, 1. / resistance);
  SSNTypeV2T::setParameters(emptyA, emptyB, emptyC, conductance);
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::Switch::clone(String name) {
  auto copy = SharedFactory<Switch>::make(name, mLogLevel);
  copy->setParameters(**mOpenResistance, **mClosedResistance, **mIsClosed);
  return copy;
}

SP::Ph1::SSN::SeriesRLC::SeriesRLC(String uid, String name,
                                   Logger::Level logLevel)
    : SSNTypeV2T(uid, name, logLevel),
      mResistance(mAttributes->create<Real>("R")),
      mInductance(mAttributes->create<Real>("L")),
      mCapacitance(mAttributes->create<Real>("C")) {}

void SP::Ph1::SSN::SeriesRLC::setParameters(Real resistanceOhm,
                                            Real inductanceHenry,
                                            Real capacitanceFarad) {
  requirePositiveFinite(resistanceOhm, "Resistance");
  requirePositiveFinite(inductanceHenry, "Inductance");
  requirePositiveFinite(capacitanceFarad, "Capacitance");
  **mResistance = resistanceOhm;
  **mInductance = inductanceHenry;
  **mCapacitance = capacitanceFarad;

  Matrix a(2, 2), b(2, 1), c(1, 2), d = Matrix::Zero(1, 1);
  a << 0., 1. / capacitanceFarad, -1. / inductanceHenry,
      -resistanceOhm / inductanceHenry;
  b << 0., 1. / inductanceHenry;
  c << 0., 1.;
  SSNTypeV2T::setParameters(a.cast<Complex>(), b.cast<Complex>(),
                            c.cast<Complex>(), d.cast<Complex>());
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::SeriesRLC::clone(String name) {
  auto copy = SharedFactory<SeriesRLC>::make(name, mLogLevel);
  copy->setParameters(**mResistance, **mInductance, **mCapacitance);
  return copy;
}

SP::Ph1::SSN::ImpedanceLoad::ImpedanceLoad(String uid, String name,
                                           Logger::Level logLevel)
    : SSNTypeV2T(uid, name, logLevel),
      mActivePower(mAttributes->create<Real>("P")),
      mReactivePower(mAttributes->create<Real>("Q")),
      mNominalVoltage(mAttributes->create<Real>("Vnom")) {}

void SP::Ph1::SSN::ImpedanceLoad::setParameters(Real activePowerW,
                                                Real reactivePowerVar,
                                                Real nominalVoltageV) {
  if (!Math::isFinite(activePowerW) || !Math::isFinite(reactivePowerVar))
    throw std::invalid_argument(
        "Load active and reactive power must be finite.");
  requirePositiveFinite(nominalVoltageV, "Load nominal voltage");
  const Complex apparentPower(activePowerW, reactivePowerVar);
  if (std::abs(apparentPower) <= std::numeric_limits<Real>::epsilon())
    throw std::invalid_argument("Impedance load power must be non-zero.");

  const Complex admittance =
      std::conj(apparentPower) / (nominalVoltageV * nominalVoltageV);
  if (!Math::isFinite(admittance) || std::abs(admittance) <= DOUBLE_EPSILON)
    throw std::invalid_argument(
        "Impedance load admittance must be finite and non-zero.");
  **mActivePower = activePowerW;
  **mReactivePower = reactivePowerVar;
  **mNominalVoltage = nominalVoltageV;
  MatrixComp emptyA(0, 0), emptyB(0, 1), emptyC(1, 0),
      direct = MatrixComp::Constant(1, 1, admittance);
  SSNTypeV2T::setParameters(emptyA, emptyB, emptyC, direct);
}

SimPowerComp<Complex>::Ptr SP::Ph1::SSN::ImpedanceLoad::clone(String name) {
  auto copy = SharedFactory<ImpedanceLoad>::make(name, mLogLevel);
  copy->setParameters(**mActivePower, **mReactivePower, **mNominalVoltage);
  return copy;
}
