// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/Base/Base_Ph1_Switch.h>
#include <dpsim-models/SP/SP_Ph1_SSNTypeI2T.h>
#include <dpsim-models/SP/SP_Ph1_SSNTypeV2T.h>

namespace CPS::SP::Ph1::SSN {

/// Single-phase affine Thevenin source represented by the V-type SSN port.
class TheveninSource final : public SP::Ph1::SSNTypeV2T,
                             public SharedFactory<TheveninSource> {
public:
  using SharedFactory<TheveninSource>::make;
  TheveninSource(String uid, String name,
                 Logger::Level logLevel = Logger::Level::off);
  TheveninSource(String name, Logger::Level logLevel = Logger::Level::off)
      : TheveninSource(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Complex voltageReference, Real seriesResistanceOhm);
  Complex currentAt(Complex terminalVoltage, Real omega);

private:
  const Attribute<Complex>::Ptr mVoltageReference;
  const Attribute<Real>::Ptr mSeriesResistance;
};

/// Single-phase ideal current source represented as an affine V-type SSN port.
class CurrentSource final : public SP::Ph1::SSNTypeV2T,
                            public SharedFactory<CurrentSource> {
public:
  using SharedFactory<CurrentSource>::make;
  CurrentSource(String uid, String name,
                Logger::Level logLevel = Logger::Level::off);
  CurrentSource(String name, Logger::Level logLevel = Logger::Level::off)
      : CurrentSource(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Complex currentReference);
  Complex currentAt(Complex terminalVoltage, Real omega);

private:
  const Attribute<Complex>::Ptr mCurrentReference;
};

/// Single-phase constant-PQ source represented by its nominal-voltage phasor current.
class PQInjection final : public SP::Ph1::SSNTypeV2T,
                          public SharedFactory<PQInjection> {
public:
  using SharedFactory<PQInjection>::make;
  PQInjection(String uid, String name,
              Logger::Level logLevel = Logger::Level::off);
  PQInjection(String name, Logger::Level logLevel = Logger::Level::off)
      : PQInjection(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real activePowerW, Real reactivePowerVar,
                     Complex nominalVoltage);
  Complex currentAt(Complex terminalVoltage, Real omega);

private:
  const Attribute<Real>::Ptr mActivePower;
  const Attribute<Real>::Ptr mReactivePower;
  const Attribute<Complex>::Ptr mNominalVoltage;
  const Attribute<Complex>::Ptr mCurrentReference;
};

/// Single-phase phasor-domain synchronous generator SSN port.
///
/// SP uses the generator's solved P/Q operating point as an algebraic
/// positive-sequence current injection; rotor and controller states remain in
/// the DP/EMT machine models.
class SynchronGenerator final : public SP::Ph1::SSNTypeV2T,
                                public SharedFactory<SynchronGenerator> {
public:
  using SharedFactory<SynchronGenerator>::make;
  SynchronGenerator(String uid, String name,
                    Logger::Level logLevel = Logger::Level::off);
  SynchronGenerator(String name, Logger::Level logLevel = Logger::Level::off)
      : SynchronGenerator(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real activePowerW, Real reactivePowerVar,
                     Complex nominalVoltage);
  Complex currentAt(Complex terminalVoltage, Real omega);

private:
  const Attribute<Real>::Ptr mActivePower;
  const Attribute<Real>::Ptr mReactivePower;
  const Attribute<Complex>::Ptr mNominalVoltage;
  const Attribute<Complex>::Ptr mCurrentReference;
};

/// Single-phase resistor expressed as a stateless SSN voltage-current map.
class Resistor final : public SP::Ph1::SSNTypeV2T,
                       public SharedFactory<Resistor> {
public:
  using SharedFactory<Resistor>::make;
  Resistor(String uid, String name,
           Logger::Level logLevel = Logger::Level::off);
  Resistor(String name, Logger::Level logLevel = Logger::Level::off)
      : Resistor(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real resistanceOhm);
  Complex admittanceAt(Real omega) {
    calculateAdmittance(omega);
    return mAdmittance;
  }

private:
  const Attribute<Real>::Ptr mResistance;
};

/// Single-phase inductor, with current as its state and terminal voltage input.
class Inductor final : public SP::Ph1::SSNTypeV2T,
                       public SharedFactory<Inductor> {
public:
  using SharedFactory<Inductor>::make;
  Inductor(String uid, String name,
           Logger::Level logLevel = Logger::Level::off);
  Inductor(String name, Logger::Level logLevel = Logger::Level::off)
      : Inductor(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real inductanceHenry);
  Complex admittanceAt(Real omega) {
    calculateAdmittance(omega);
    return mAdmittance;
  }

private:
  const Attribute<Real>::Ptr mInductance;
};

/// Single-phase fundamental-frequency equivalent of an odd-symmetric,
/// piecewise-linear saturating inductor. SP linearizes its fundamental current
/// at the initialized voltage phasor; DP/EMT retain the nonlinear waveform.
class PiecewiseLinearInductor final
    : public SP::Ph1::SSNTypeV2T,
      public SharedFactory<PiecewiseLinearInductor> {
public:
  using SharedFactory<PiecewiseLinearInductor>::make;
  PiecewiseLinearInductor(String uid, String name,
                          Logger::Level logLevel = Logger::Level::off);
  PiecewiseLinearInductor(String name,
                          Logger::Level logLevel = Logger::Level::off)
      : PiecewiseLinearInductor(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real nominalFrequency,
                     const std::vector<Real> &fluxBreakpoints,
                     const std::vector<Real> &currentBreakpoints);
  void initializeFromNodesAndTerminals(Real frequency) override;

private:
  Real fundamentalCurrent(Real fluxPeak) const;
  Real fundamentalGain(Real fluxPeak) const;

  Real mNominalFrequency = 0.0;
  std::vector<Real> mFluxBreakpoints;
  std::vector<Real> mCurrentBreakpoints;
};

/// Single-phase capacitor, with terminal voltage as its state and current input.
class Capacitor final : public SP::Ph1::SSNTypeI2T,
                        public SharedFactory<Capacitor> {
public:
  using SharedFactory<Capacitor>::make;
  Capacitor(String uid, String name,
            Logger::Level logLevel = Logger::Level::off);
  Capacitor(String name, Logger::Level logLevel = Logger::Level::off)
      : Capacitor(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real capacitanceFarad);
  Complex admittanceAt(Real omega) {
    calculateAdmittance(omega);
    return mAdmittance;
  }

private:
  const Attribute<Real>::Ptr mCapacitance;
};

/// Single-phase switch with an explicit open/closed conductance update.
class Switch final : public SP::Ph1::SSNTypeV2T,
                     public Base::Ph1::Switch,
                     public SharedFactory<Switch> {
public:
  using SharedFactory<Switch>::make;
  Switch(String uid, String name, Logger::Level logLevel = Logger::Level::off);
  Switch(String name, Logger::Level logLevel = Logger::Level::off)
      : Switch(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real openResistance, Real closedResistance,
                     Bool closed = false);
  void openSwitch() override;
  void closeSwitch() override;
  Complex admittanceAt(Real omega) {
    calculateAdmittance(omega);
    return mAdmittance;
  }

private:
  void applyState();
};

/// Single-phase series RLC branch; states are capacitor voltage and inductor current.
class SeriesRLC final : public SP::Ph1::SSNTypeV2T,
                        public SharedFactory<SeriesRLC> {
public:
  using SharedFactory<SeriesRLC>::make;
  SeriesRLC(String uid, String name,
            Logger::Level logLevel = Logger::Level::off);
  SeriesRLC(String name, Logger::Level logLevel = Logger::Level::off)
      : SeriesRLC(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real resistanceOhm, Real inductanceHenry,
                     Real capacitanceFarad);
  Complex admittanceAt(Real omega) {
    calculateAdmittance(omega);
    return mAdmittance;
  }

private:
  const Attribute<Real>::Ptr mResistance;
  const Attribute<Real>::Ptr mInductance;
  const Attribute<Real>::Ptr mCapacitance;
};

/// Single-phase constant-impedance load derived from nominal P/Q and voltage.
class ImpedanceLoad final : public SP::Ph1::SSNTypeV2T,
                            public SharedFactory<ImpedanceLoad> {
public:
  using SharedFactory<ImpedanceLoad>::make;
  ImpedanceLoad(String uid, String name,
                Logger::Level logLevel = Logger::Level::off);
  ImpedanceLoad(String name, Logger::Level logLevel = Logger::Level::off)
      : ImpedanceLoad(name, name, logLevel) {}
  SimPowerComp<Complex>::Ptr clone(String name) override;
  void setParameters(Real activePowerW, Real reactivePowerVar,
                     Real nominalVoltageV);
  Complex admittanceAt(Real omega) {
    calculateAdmittance(omega);
    return mAdmittance;
  }

private:
  const Attribute<Real>::Ptr mActivePower;
  const Attribute<Real>::Ptr mReactivePower;
  const Attribute<Real>::Ptr mNominalVoltage;
};

} // namespace CPS::SP::Ph1::SSN
