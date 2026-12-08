// SPDX-License-Identifier: MPL-2.0
#include <dpsim-models/EMT/EMT_Ph3_SSN_SynchronGeneratorFullOrder.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace CPS;
namespace CPS::EMT::Ph3::SSN {
class EMTFullOrderSynchronGeneratorJacobianCheck {
public:
  static void run() {
    auto machine = SynchronGeneratorFullOrder::make("full_order_jacobian");
    machine->setParametersOperationalPerUnit(100e6, 230e3, 50., 2, 1300., 0.003,
                                             1.8, 1.7, 0.3, 0.55, 0.2, 0.2,
                                             0.15, 8., 0.4, 0.03, 0.05, 3.5);
    machine->setGovernorTurbineParameters(0.05, 0.2, 0.5);
    machine->calcStateSpaceMatrixDQ();
    const Real base = 230e3 * std::sqrt(2. / 3.);
    Matrix x(11, 1);
    x << 0.92, 0.18, -0.07, 0.84, 0.11, -0.04, 0.02, 0.23, 1.015, 0.7, 0.8;
    Matrix u(3, 1);
    for (Int p = 0; p < 3; ++p)
      u(p, 0) = base * std::cos(-2. * PI * p / 3.);
    Matrix A, B, C, D, fp, fm, yp, ym;
    machine->linearize(x, u, A, B, C, D);
    Real maxError = 0.;
    const auto check = [&maxError](Real a, Real n) {
      maxError =
          std::max(maxError, std::abs(a - n) / std::max(1., std::abs(n)));
    };
    for (Int c = 0; c < 11; ++c) {
      const Real h = 1e-6 * std::max(1., std::abs(x(c, 0)));
      Matrix xp = x, xm = x;
      xp(c, 0) += h;
      xm(c, 0) -= h;
      machine->evaluate(xp, u, fp, yp);
      machine->evaluate(xm, u, fm, ym);
      for (Int r = 0; r < 11; ++r)
        check(A(r, c), (fp(r, 0) - fm(r, 0)) / (2. * h));
      for (Int r = 0; r < 3; ++r)
        check(C(r, c), (yp(r, 0) - ym(r, 0)) / (2. * h));
    }
    for (Int c = 0; c < 3; ++c) {
      const Real h = 1e-5;
      Matrix up = u, um = u;
      up(c, 0) += h;
      um(c, 0) -= h;
      machine->evaluate(x, up, fp, yp);
      machine->evaluate(x, um, fm, ym);
      for (Int r = 0; r < 11; ++r)
        check(B(r, c), (fp(r, 0) - fm(r, 0)) / (2. * h));
      for (Int r = 0; r < 3; ++r)
        check(D(r, c), (yp(r, 0) - ym(r, 0)) / (2. * h));
    }
    if (maxError > 3e-5 || !fp.allFinite() || !yp.allFinite())
      throw std::runtime_error("EMT full-order SSN generator Jacobian failed.");
    std::cout << "EMT full-order SSN Jacobian passed; max scaled error="
              << maxError << '\n';
  }
};
} // namespace CPS::EMT::Ph3::SSN
int main() {
  CPS::EMT::Ph3::SSN::EMTFullOrderSynchronGeneratorJacobianCheck::run();
}
