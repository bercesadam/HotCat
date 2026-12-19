#pragma once
#include "si_units.h"

// Include KetCat headers
#include "core_types.h"
#include "hilbert_space/state_vector.h"
#include "solvers/crank_nicolson_solver.h"

namespace HotCat
{
	using KetCat::real_t;
	using KetCat::natural_t;
    using KetCat::complex_t;
	using KetCat::coordinate_t;
    using KetCat::five_band_matrix_t;

	using material_id_t = uint8_t;

    using KetCat::MAINDIAGONAL, KetCat::SUBDIAGONAL, KetCat::SUPERDIAGONAL,
          KetCat::LOWER_FAR, KetCat::UPPER_FAR;

	/// @brief Type alias for a 2D heat field represented using the original KetCat state vector type.
	template <natural_t _DiscretizationSteps>
	using HeatField2D = KetCat::StateVector<
        KetCat::InfiniteHilbertSpace<2_D, _DiscretizationSteps, static_cast<real_t>(_DiscretizationSteps)>
    >;


    /// @brief Policy class for the heat diffusion equation:
    ///   ∂T/∂t = α ∇²T
    /// Crank-Nicolson implicit formulation:
    ///   (I - (Δt/2)·L) Tⁿ⁺¹ = (I + (Δt/2)·L) Tⁿ
    struct HeatDiffusionPolicy
    {
        static constexpr KetCat::complex_t factorA(KetCat::real_t dt) noexcept
        {
            // A side of the equation: -dt / 2.0
            return KetCat::complex_t(-dt / 2.0, 0.0);
        }

        static constexpr KetCat::complex_t factorB(KetCat::real_t dt) noexcept
        {
            // B side of the equation: +dt / 2.0
            return KetCat::complex_t(dt / 2.0, 0.0);
        }
    };

    template<natural_t LevelCount>
	using CNSolver =
        KetCat::CrankNicolsonSolver<LevelCount,
        KetCat::LinearSolverBackend::FiveBandGaussianElimination,
        HeatDiffusionPolicy>;
}