
#pragma once
#include "hotcat.h"

namespace HotCat
{
    /// @brief Creates a two-dimensional Laplacian operator for a square spatial grid.
    ///
    /// Constructs the discrete 2D Laplacian using a five-point finite difference
    /// stencil and stores the resulting operator in a five-band matrix.
    ///
    /// The discretized Laplacian is defined as:
    ///
    /// @f[
    /// \nabla^2 u_{i,j} \approx
    /// \frac{
    /// u_{i-1,j} + u_{i+1,j} +
    /// u_{i,j-1} + u_{i,j+1} - 4u_{i,j}
    /// }{h^2}
    /// @f]
    ///
    /// The resulting matrix contains:
    /// - Main diagonal: Central coefficient @f$-4/h^2@f$.
    /// - Subdiagonal: Coupling to the left neighbouring cell.
    /// - Superdiagonal: Coupling to the right neighbouring cell.
    /// - Lower far diagonal: Coupling to the upper neighbouring cell.
    /// - Upper far diagonal: Coupling to the lower neighbouring cell.
    ///
    /// Horizontal connections crossing row boundaries are explicitly excluded
    /// to prevent unintended coupling between non-adjacent grid cells.
    ///
    /// Boundary conditions are not imposed by this function. Their treatment
    /// is delegated to the corresponding boundary condition mutators.
    ///
    /// @tparam SpatialDim Number of grid cells along each spatial dimension.
    ///                    The resulting grid contains SpatialDim * SpatialDim cells.
    ///
    /// @param SpatialStep Spatial grid spacing in the corresponding length unit.
    ///                    Defaults to 1.0.
    ///
    /// @return Five-band matrix containing the discrete 2D Laplacian operator.
    ///
    /// @note The function is constexpr and noexcept, allowing compile-time
    ///       operator construction when the input permits constant evaluation.
    ///
    template<natural_t SpatialDim>
    [[nodiscard]] constexpr auto CreateLaplacian2D(
        real_t SpatialStep = 1.0) noexcept
    {
        five_band_matrix_t<SpatialDim> L{};

        const real_t InvH2 = 1.0 / (SpatialStep * SpatialStep);
        const natural_t SystemSize = SpatialDim * SpatialDim;

        const complex_t CenterVal = complex_t::fromReal(-4.0 * InvH2);
        const complex_t NeighborVal = complex_t::fromReal(1.0 * InvH2);

        for (natural_t I = 0; I < SystemSize; ++I)
        {
            /// Main diagonal: central coefficient of the five-point stencil.
            L[MAINDIAGONAL][I] = CenterVal;

            /// Horizontal neighbours: prevent connections across grid row boundaries.
            if (I > 0)
            {
                L[SUBDIAGONAL][I] =
                    (I % SpatialDim != 0) ? NeighborVal : complex_t::zero();
            }

            if (I + 1 < SystemSize)
            {
                L[SUPERDIAGONAL][I] =
                    ((I + 1) % SpatialDim != 0) ? NeighborVal : complex_t::zero();
            }

            /// Vertical neighbours: connections separated by one complete grid row.
            if (I >= SpatialDim)
            {
                L[LOWER_FAR][I] = NeighborVal;
            }

            if (I + SpatialDim < SystemSize)
            {
                L[UPPER_FAR][I] = NeighborVal;
            }
        }

        return L;
    }
}
