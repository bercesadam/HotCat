
#pragma once
#include "hotcat.h"
#include "matmap.h"
#include "material.h"
#include <algorithm>
#include <vector>

namespace HotCat
{
    /// @brief Dynamic material property handler for 2D heat diffusion simulations.
    ///
    /// Constructs a conservative 2D heat conduction operator based on the
    /// current temperature field and the spatial distribution of materials.
    ///
    /// The operator accounts for temperature-dependent material properties
    /// and uses harmonic averaging of thermal conductivity at interfaces
    /// between adjacent cells.
    ///
    /// @tparam GridSize Number of cells along each dimension of the square grid.
    ///
    template<size_t GridSize>
    class DynamicMaterialMutator
    {
    private:
        /// @brief Reference to the spatial material map.
        const MaterialMapFile<GridSize>& m_Grid;

        /// @brief Reference to the collection of available materials.
        const std::vector<Material>& m_Materials;

        /// @brief Reference temperature used for gas density correction [K].
        static constexpr double T0 = 293.15;

        /// @brief Finds a material by its unique identifier.
        ///
        /// @param MaterialId Unique identifier of the requested material.
        ///
        /// @return Pointer to the matching material, or nullptr if not found.
        ///
        [[nodiscard]] const Material* FindMaterial(int MaterialId) const noexcept
        {
            auto It = std::find_if(m_Materials.begin(), m_Materials.end(),
                [MaterialId](const Material& Material) { return Material.id == MaterialId; });

            return (It != m_Materials.end()) ? &(*It) : nullptr;
        }

        /// @brief Calculates the effective thermal properties of a material.
        ///
        /// Returns the thermal conductivity and volumetric heat capacity
        /// based on the current absolute temperature.
        ///
        /// For gases, the density is corrected using the ideal gas
        /// approximation at constant pressure:
        ///
        /// @f[
        /// \rho(T) = \rho_0 \frac{T_0}{T}
        /// @f]
        ///
        /// The volumetric heat capacity is calculated as:
        ///
        /// @f[
        /// C_V = \rho(T) \cdot c
        /// @f]
        ///
        /// Invalid materials or non-positive material properties result
        /// in zero thermal conductivity and zero volumetric heat capacity.
        ///
        /// @param MaterialId Unique identifier of the material.
        /// @param TemperatureK Current absolute temperature [K].
        ///
        /// @return Pair containing thermal conductivity [W/(m*K)]
        ///         and volumetric heat capacity [J/(m^3*K)].
        ///
        [[nodiscard]] std::pair<double, double> GetThermalProps(
            int MaterialId, double TemperatureK) const noexcept
        {
            const Material* Mat = FindMaterial(MaterialId);

            if (!Mat || Mat->lambda <= 0.0 ||
                Mat->density <= 0.0 || Mat->c <= 0.0)
            {
                return { 0.0, 0.0 };
            }

            double Rho = Mat->density;

            if (Mat->isGas())
            {
                const double SafeT = std::max(TemperatureK, 1.0);
                Rho *= (T0 / SafeT);
            }

            const double RhoC = Rho * Mat->c;

            return { Mat->lambda, RhoC };
        }

        /// @brief Calculates the harmonic mean of two thermal conductivities.
        ///
        /// The harmonic mean is used to determine the effective thermal
        /// conductivity at the interface between two adjacent cells.
        ///
        /// @f[
        /// \lambda_{ij} =
        /// \frac{2\lambda_i\lambda_j}{\lambda_i+\lambda_j}
        /// @f]
        ///
        /// Returns zero if either conductivity is non-positive.
        ///
        /// @param LambdaA Thermal conductivity of the first material [W/(m*K)].
        /// @param LambdaB Thermal conductivity of the second material [W/(m*K)].
        ///
        /// @return Harmonic mean of the two thermal conductivities.
        ///
        [[nodiscard]] static double HarmonicLambda(
            double LambdaA, double LambdaB) noexcept
        {
            if (LambdaA <= 0.0 || LambdaB <= 0.0)
            {
                return 0.0;
            }

            return (2.0 * LambdaA * LambdaB) / (LambdaA + LambdaB);
        }

    public:
        /// @brief Constructs a dynamic material property handler.
        ///
        /// @param Grid Reference to the spatial material map.
        /// @param Materials Reference to the available material definitions.
        ///
        /// @note Both referenced objects must outlive this instance.
        ///
        DynamicMaterialMutator(
            const MaterialMapFile<GridSize>& Grid,
            const std::vector<Material>& Materials)
            : m_Grid(Grid), m_Materials(Materials)
        {}

        /// @brief Builds the conservative 2D heat conduction operator.
        ///
        /// Constructs the discretized heat conduction operator using
        /// the current temperature field and the corresponding material
        /// properties.
        ///
        /// The discretized heat equation is:
        ///
        /// @f[
        /// \frac{\partial T_i}{\partial t} =
        /// \frac{1}{\rho_i c_i}
        /// \sum_{j \in N(i)}
        /// \frac{\lambda_{ij}}{h^2}(T_j-T_i)
        /// @f]
        ///
        /// where:
        /// - @f$T_i@f$ is the temperature of the current cell.
        /// - @f$N(i)@f$ is the set of adjacent cells.
        /// - @f$\lambda_{ij}@f$ is the harmonic mean of the thermal
        ///   conductivities at the interface.
        /// - @f$\rho_i@f$ is the material density.
        /// - @f$c_i@f$ is the specific heat capacity.
        /// - @f$h@f$ is the spatial grid spacing.
        ///
        /// The resulting operator uses a five-point stencil represented
        /// by a five-band matrix:
        ///
        /// - Main diagonal: Negative sum of the outgoing heat transfer coefficients.
        /// - Subdiagonal: Coupling to the left neighbouring cell.
        /// - Superdiagonal: Coupling to the right neighbouring cell.
        /// - Lower far diagonal: Coupling to the upper neighbouring cell.
        /// - Upper far diagonal: Coupling to the lower neighbouring cell.
        ///
        /// Homogeneous Neumann boundary conditions are applied at the
        /// outer boundaries, resulting in zero heat flux across the
        /// boundaries of the computational domain.
        ///
        /// @param L Output five-band matrix representing the heat conduction operator.
        /// @param CurrentTemperatureState Current temperature field used
        ///        to evaluate temperature-dependent material properties.
        ///
        /// @note The operator is reconstructed on every invocation.
        ///
        /// @warning The previous contents of the output matrix are overwritten.
        ///
        void apply(
            five_band_matrix_t<GridSize>& L,
            const HeatField2D<GridSize>& CurrentTemperatureState) const
        {
            const double H = m_Grid.getCellSize();
            const double InvH2 = 1.0 / (H * H);
            const natural_t TotalNodes = GridSize * GridSize;

            /// Initialize all matrix diagonals before constructing the operator.
            for (natural_t Idx = 0; Idx < TotalNodes; ++Idx)
            {
                L[MAINDIAGONAL][Idx] = complex_t::zero();
                L[SUBDIAGONAL][Idx] = complex_t::zero();
                L[SUPERDIAGONAL][Idx] = complex_t::zero();
                L[LOWER_FAR][Idx] = complex_t::zero();
                L[UPPER_FAR][Idx] = complex_t::zero();
            }

            std::vector<double> Lambda(TotalNodes, 0.0);
            std::vector<double> RhoC(TotalNodes, 0.0);

            /// Evaluate the thermal properties of every grid cell.
            for (natural_t Idx = 0; Idx < TotalNodes; ++Idx)
            {
                const int MaterialId = m_Grid.getMaterialId(Idx);
                const double TemperatureK = CurrentTemperatureState[Idx].re;

                auto [LambdaValue, RhoCValue] =
                    GetThermalProps(MaterialId, TemperatureK);

                Lambda[Idx] = LambdaValue;
                RhoC[Idx] = RhoCValue;
            }

            for (natural_t Y = 0; Y < GridSize; ++Y)
            {
                for (natural_t X = 0; X < GridSize; ++X)
                {
                    const natural_t I = Y * GridSize + X;

                    /// Skip cells without valid thermal conductivity or heat capacity.
                    if (RhoC[I] <= 0.0 || Lambda[I] <= 0.0)
                    {
                        continue;
                    }

                    double DiagSum = 0.0;
                    const double Scale = InvH2 / RhoC[I];

                    /// Left neighbour: (X - 1, Y), linear index I - 1.
                    if (X > 0)
                    {
                        const natural_t J = I - 1;
                        const double LambdaIJ = HarmonicLambda(Lambda[I], Lambda[J]);
                        const double Coeff = LambdaIJ * Scale;

                        L[SUBDIAGONAL][I] = complex_t::fromReal(Coeff);
                        DiagSum += Coeff;
                    }

                    /// Right neighbour: (X + 1, Y), linear index I + 1.
                    if (X + 1 < GridSize)
                    {
                        const natural_t J = I + 1;
                        const double LambdaIJ = HarmonicLambda(Lambda[I], Lambda[J]);
                        const double Coeff = LambdaIJ * Scale;

                        L[SUPERDIAGONAL][I] = complex_t::fromReal(Coeff);
                        DiagSum += Coeff;
                    }

                    /// Upper neighbour: (X, Y - 1), linear index I - GridSize.
                    if (Y > 0)
                    {
                        const natural_t J = I - GridSize;
                        const double LambdaIJ = HarmonicLambda(Lambda[I], Lambda[J]);
                        const double Coeff = LambdaIJ * Scale;

                        L[LOWER_FAR][I] = complex_t::fromReal(Coeff);
                        DiagSum += Coeff;
                    }

                    /// Lower neighbour: (X, Y + 1), linear index I + GridSize.
                    if (Y + 1 < GridSize)
                    {
                        const natural_t J = I + GridSize;
                        const double LambdaIJ = HarmonicLambda(Lambda[I], Lambda[J]);
                        const double Coeff = LambdaIJ * Scale;

                        L[UPPER_FAR][I] = complex_t::fromReal(Coeff);
                        DiagSum += Coeff;
                    }

                    /// Apply the zero-flux Neumann boundary condition.
                    /// The main diagonal balances the contributions from all existing neighbours.
                    L[MAINDIAGONAL][I] = complex_t::fromReal(-DiagSum);
                }
            }
        }
    };
}
