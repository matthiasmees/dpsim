/* Copyright 2017-2021 Institute for Automation of Complex Power Systems,
 *                     EONERC, RWTH Aachen University
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 *********************************************************************************/

#include <dpsim-models/SimPowerComp.h>
#include <dpsim/ODESolver.h>
#if SUNDIALS_VERSION_MAJOR >= 6
#include <sundials/sundials_context.h>
#endif

using namespace DPsim;

ODESolver::ODESolver(String name, const CPS::ODEInterface::Ptr &comp,
                     bool implicit_integration, Real timestep)
    : Solver(name, CPS::Logger::Level::info), mComponent(comp),
      mImplicitIntegration(implicit_integration), mTimestep(timestep) {
  mProbDim = mComponent->mOdePreState->get().rows();
  initialize();
}

void ODESolver::initialize() {
#if SUNDIALS_VERSION_MAJOR >= 6
  if (SUNContext_Create(SUN_COMM_NULL, &mSunContext) != SUN_SUCCESS)
    throw CPS::Exception();
  mStates = N_VNew_Serial(mProbDim, mSunContext);
#else
  mStates = N_VNew_Serial(mProbDim);
#endif
  // Set initial value: (Different from DAESolver), only for already initialized components!
  // XXX
  N_VSetArrayPointer((**mComponent->mOdePostState).data(), mStates);
  // Forbid SUNdials from deleting the underlying state vector (which is managed
  // by our attribute / shared_ptr system)
  NV_OWN_DATA_S(mStates) = false;

  // Analogous to DAESolver
  CPS::ODEInterface::Ptr dummy = mComponent;
  mStSpFunction = [dummy](double t, const double y[], double ydot[]) {
    dummy->odeStateSpace(t, y, ydot);
  };
  mJacFunction = [dummy](double t, const double y[], double fy[], double J[],
                         double tmp1[], double tmp2[], double tmp3[]) {
    dummy->odeJacobian(t, y, fy, J, tmp1, tmp2, tmp3);
  };
}

int ODESolver::StateSpaceWrapper(SundialsReal t, N_Vector y, N_Vector ydot,
                                 void *user_data) {
  ODESolver *self = reinterpret_cast<ODESolver *>(user_data);
  return self->StateSpace(t, y, ydot);
}

int ODESolver::StateSpace(SundialsReal t, N_Vector y, N_Vector ydot) {
  mStSpFunction(t, NV_DATA_S(y), NV_DATA_S(ydot));
  return 0;
}

int ODESolver::JacobianWrapper(SundialsReal t, N_Vector y, N_Vector fy, SUNMatrix J,
                               void *user_data, N_Vector tmp1, N_Vector tmp2,
                               N_Vector tmp3) {
  ODESolver *self = reinterpret_cast<ODESolver *>(user_data);
  return self->Jacobian(t, y, fy, J, tmp1, tmp2, tmp3);
}

int ODESolver::Jacobian(SundialsReal t, N_Vector y, N_Vector fy, SUNMatrix J,
                        N_Vector tmp1, N_Vector tmp2, N_Vector tmp3) {
  mJacFunction(t, NV_DATA_S(y), NV_DATA_S(fy), SM_DATA_D(J), NV_DATA_S(tmp1),
               NV_DATA_S(tmp2), NV_DATA_S(tmp3));
  return 0;
}

Real ODESolver::step(Real initial_time) {
  // Not absolutely necessary; realtype by default double (same as Real)
  SundialsReal T0 = (SundialsReal)initial_time;
  SundialsReal Tf = (SundialsReal)initial_time + mTimestep;

  /// Number of integration steps
  long int nst;
  /// Number of error test fails
  long int netf;

  mComponent->mOdePostState->set(mComponent->mOdePreState->get());

  // Better allocate the arkode memory here to prevent numerical problems
#if SUNDIALS_VERSION_MAJOR >= 6
  mArkode_mem = ARKStepCreate(
      mImplicitIntegration ? nullptr : &ODESolver::StateSpaceWrapper,
      mImplicitIntegration ? &ODESolver::StateSpaceWrapper : nullptr,
      initial_time, mStates, mSunContext);
#else
  mArkode_mem = ARKodeCreate();
#endif
  if (check_flag(mArkode_mem, "ARKodeCreate", 0))
    mFlag = 1;

  mFlag = ARKodeSetUserData(mArkode_mem, this);
  if (check_flag(&mFlag, "ARKodeSetUserData", 1))
    mFlag = 1;

  /* Call ARKodeInit to initialize the integrator memory and specify the
   * right-hand side function in y'=f(t,y), the inital time T0, and
   * the initial dependent variable vector y(fluxes+mech. vars).
   */
  if (mImplicitIntegration) {
#if SUNDIALS_VERSION_MAJOR >= 6
    // ARKStepCreate binds the implicit right-hand side.
#else
    mFlag = ARKodeInit(mArkode_mem, NULL, &ODESolver::StateSpaceWrapper,
                       initial_time, mStates);
    if (check_flag(&mFlag, "ARKodeInit", 1))
      throw CPS::Exception();
#endif

    // Initialize dense matrix data structure
#if SUNDIALS_VERSION_MAJOR >= 6
    A = SUNDenseMatrix(mProbDim, mProbDim, mSunContext);
#else
    A = SUNDenseMatrix(mProbDim, mProbDim);
#endif
    if (check_flag((void *)A, "SUNDenseMatrix", 0))
      throw CPS::Exception();

    // Initialize linear solver
#if SUNDIALS_VERSION_MAJOR >= 6
    LS = SUNLinSol_Dense(mStates, A, mSunContext);
#else
    LS = SUNDenseLinearSolver(mStates, A);
#endif
    if (check_flag((void *)LS, "SUNDenseLinearSolver", 0))
      throw CPS::Exception();

    // Attach matrix and linear solver
#if SUNDIALS_VERSION_MAJOR >= 6
    mFlag = ARKodeSetLinearSolver(mArkode_mem, LS, A);
#else
    mFlag = ARKDlsSetLinearSolver(mArkode_mem, LS, A);
#endif
    if (check_flag(&mFlag, "ARKDlsSetLinearSolver", 1))
      throw CPS::Exception();

    // Set Jacobian routine
#if SUNDIALS_VERSION_MAJOR >= 6
    mFlag = ARKodeSetJacFn(mArkode_mem, &ODESolver::JacobianWrapper);
#else
    mFlag = ARKDlsSetJacFn(mArkode_mem, &ODESolver::JacobianWrapper);
#endif
    if (check_flag(&mFlag, "ARKDlsSetJacFn", 1))
      throw CPS::Exception();
  } else {
#if SUNDIALS_VERSION_MAJOR >= 6
    // ARKStepCreate binds the explicit right-hand side.
#else
    mFlag = ARKodeInit(mArkode_mem, &ODESolver::StateSpaceWrapper, NULL,
                       initial_time, mStates);
    if (check_flag(&mFlag, "ARKodeInit", 1))
      throw CPS::Exception();
#endif
  }

  mFlag = ARKodeSStolerances(mArkode_mem, reltol, abstol);
  if (check_flag(&mFlag, "ARKodeSStolerances", 1))
    mFlag = 1;

  // Main integrator loop
  SundialsReal t = T0;
  while (Tf - t > 1.0e-15) {
#if SUNDIALS_VERSION_MAJOR >= 6
    mFlag = ARKodeEvolve(mArkode_mem, Tf, mStates, &t, ARK_NORMAL);
#else
    mFlag = ARKode(mArkode_mem, Tf, mStates, &t, ARK_NORMAL);
#endif
    if (check_flag(&mFlag, "ARKode", 1))
      break;
  }

  // Get some statistics to check for numerical problems (instability, blow-up etc)
  mFlag = ARKodeGetNumSteps(mArkode_mem, &nst);
  if (check_flag(&mFlag, "ARKodeGetNumSteps", 1))
    return 1;
  mFlag = ARKodeGetNumErrTestFails(mArkode_mem, &netf);
  if (check_flag(&mFlag, "ARKodeGetNumErrTestFails", 1))
    return 1;

  ARKodeFree(&mArkode_mem);
  SUNLinSolFree(LS);
  SUNMatDestroy(A);

  // Print statistics:
  //std::cout << "Number Computing Steps: "<< nst << " Number Error-Test-Fails: " << netf << std::endl;
  return Tf;
}

void ODESolver::SolveTask::execute(Real time, Int timeStepCount) {
  mSolver.step(time);
}

// ARKode-Error checking functions
// Check function return value...
//	opt == 0 means SUNDIALS function allocates memory so check if
//			 returned NULL pointer
//	opt == 1 means SUNDIALS function returns a flag so check if
//			 flag >= 0
//	opt == 2 means function allocates memory so check if returned
//			 NULL pointer
int ODESolver::check_flag(void *flagvalue, const std::string &funcname,
                          int opt) {
  int *errflag;

  // Check if SUNDIALS function returned NULL pointer - no memory allocated
  if (opt == 0 && flagvalue == NULL) {
    std::cout << "\nSUNDIALS_ERROR: " << funcname
              << " failed - returned NULL pointer\n\n";
    return 1;
  }

  // Check if flag < 0
  else if (opt == 1) {
    errflag = (int *)flagvalue;
    if (*errflag < 0) {
      std::cout << "\nSUNDIALS_ERROR: " << funcname
                << " failed with flag = " << *errflag << "\n\n";
      return 1;
    }
  }

  // Check if function returned NULL pointer - no memory allocated
  else if (opt == 2 && flagvalue == NULL) {
    std::cout << "\nMEMORY_ERROR: " << funcname
              << " failed - returned NULL pointer\n\n";
    return 1;
  }

  return 0;
}

ODESolver::~ODESolver() {
  N_VDestroy(mStates);
#if SUNDIALS_VERSION_MAJOR >= 6
  if (mSunContext)
    SUNContext_Free(&mSunContext);
#endif
}
