/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#include <sundials/sundials_config.h>
#include <sundials/sundials_types.h>

namespace DPsim {
#if SUNDIALS_VERSION_MAJOR >= 6
using SundialsReal = sunrealtype;
#else
using SundialsReal = realtype;
#endif
} // namespace DPsim
