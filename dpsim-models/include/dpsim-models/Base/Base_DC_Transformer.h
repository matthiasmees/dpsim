// SPDX-FileCopyrightText: 2026 Institute for Automation of Complex Power Systems, EONERC, RWTH Aachen University
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <dpsim-models/AttributeList.h>

namespace CPS::Base::DC {

/// Shared parameters for an averaged DC/DC transformer port.
class Transformer {
public:
  /// Secondary-to-primary voltage ratio (Vsecondary / Vprimary).
  const Attribute<Real>::Ptr mRatio;
  /// Series resistance referred to the primary winding [ohm].
  const Attribute<Real>::Ptr mSeriesResistance;
  /// Series inductance referred to the primary winding [H].
  const Attribute<Real>::Ptr mSeriesInductance;
  /// Initial primary-referred branch current [A].
  const Attribute<Real>::Ptr mInitialCurrent;

  explicit Transformer(AttributeList::Ptr attributes)
      : mRatio(attributes->create<Real>("ratio", 1.0)),
        mSeriesResistance(attributes->create<Real>("R_series", 0.01)),
        mSeriesInductance(attributes->create<Real>("L_series", 0.0)),
        mInitialCurrent(attributes->create<Real>("i_init", 0.0)) {}
};

} // namespace CPS::Base::DC
