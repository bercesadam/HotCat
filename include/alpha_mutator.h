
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
        static constexpr SI::Temperature T0 = SI::Temperature(293.15);

        /// @brief Finds a material by its unique identifier.
        ///
        /// @param MaterialId Unique identifier of the requested material.
        ///
        /// @return Pointer to the matching material, or nullptr if not found.
        ///
        [[nodiscard]] const Material* findMaterial(material_id_t MaterialId) const noexcept
        {
            auto It = std::find_if(m_Materials.begin(), m_Materials.end(),
                [MaterialId](const Material& Material) { return Material.m_Id == MaterialId; });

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
        [[nodiscard]] std::pair<SI::ThermalConductivity, SI::VolumetricHeatCapacity> getThermalProps
            (material_id_t MaterialId, SI::Temperature TemperatureK) const noexcept
        {
            const Material* Mat = findMaterial(MaterialId);

			// Return zero properties for vacuum or invalid materials/non-positive properties.
            if (!Mat ||
                Mat->m_Lambda <= SI::ThermalConductivity(0.0) ||
                Mat->m_Density <= SI::Density(0.0) ||
                Mat->m_C <= SI::SpecificHeatCapacity(0.0))
            {
                return { SI::ThermalConductivity(0.0),
                         SI::VolumetricHeatCapacity(0.0) };
            }

			// Get the density of the material
            SI::Density Rho = Mat->m_Density;

			// For gases, apply the ideal gas law correction to density based on temperature.
            if (Mat->isGas())
            {
                const SI::Temperature SafeT = std::max(TemperatureK, SI::Temperature(1.0));
				const real_t IdealGasDensityFactor = T0 / SafeT;
                Rho = Rho * IdealGasDensityFactor;
            }

            const SI::VolumetricHeatCapacity RhoC = Rho * Mat->m_C;

            return { Mat->m_Lambda, RhoC };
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
            const natural_t TotalCells = GridSize * GridSize;

            const SI::Length H = static_cast<SI::Length>(m_Grid.getCellSize());
            const SI::Reciprocal<SI::Area> InvArea = SI::reciprocal(H * H);
            
            /// Initialize all matrix diagonals before constructing the operator.
            for (natural_t Idx = 0; Idx < TotalCells; ++Idx)
            {
                L[MAINDIAGONAL][Idx] = complex_t::zero();
                L[SUBDIAGONAL][Idx] = complex_t::zero();
                L[SUPERDIAGONAL][Idx] = complex_t::zero();
                L[LOWER_FAR][Idx] = complex_t::zero();
                L[UPPER_FAR][Idx] = complex_t::zero();
            }

            std::vector<SI::ThermalConductivity> Lambda(TotalCells, SI::ThermalConductivity(0.0));
            std::vector<SI::VolumetricHeatCapacity> RhoC(TotalCells, SI::VolumetricHeatCapacity(0.0));

            /// Collect the thermal properties of every grid cell
            for (natural_t Idx = 0; Idx < TotalCells; Idx++)
            {
                const material_id_t MaterialId = m_Grid.getMaterialId(Idx);
                const SI::Temperature Temperature = static_cast<SI::Temperature>(CurrentTemperatureState[Idx].re);

                auto [LambdaValue, RhoCValue] = getThermalProps(MaterialId, Temperature);

                Lambda[Idx] = LambdaValue;
                RhoC[Idx] = RhoCValue;
            }

            for (natural_t Y = 0; Y < GridSize; Y++)
            {
                for (natural_t X = 0; X < GridSize; X++)
                {
                    const natural_t I = Y * GridSize + X;

                    /// Skip cells without valid thermal conductivity or heat capacity.
                    if (RhoC[I] <= SI::VolumetricHeatCapacity(0.0) ||
                        Lambda[I] <= SI::ThermalConductivity(0.0))
                    {
                        continue;
                    }

                    real_t DiagSum = 0.0;
                    const auto InvHeatCapacityPerArea = InvArea / RhoC[I];

					auto LambdaHarmonicMean = [](const SI::ThermalConductivity& a, const SI::ThermalConductivity& b) -> SI::ThermalConductivity
                        {
                            if (a <= SI::ThermalConductivity(0.0) || b <= SI::ThermalConductivity(0.0))
                            {
                                return SI::ThermalConductivity(0.0);
                            }
                            return (2.0 * a * b) / (a + b);
                        };

					auto CalculateCouplingCoefficient = [&](const natural_t I, const natural_t J) -> real_t
					{
                        const SI::Reciprocal<SI::Time> Coeff =
                            LambdaHarmonicMean(Lambda[I], Lambda[J]) * InvHeatCapacityPerArea;
						return static_cast<real_t>(Coeff);
					};

                    /// Left neighbour: (X - 1, Y), linear index I - 1.
                    if (X > 0)
                    {
                        const natural_t J = I - 1;
						const real_t Coeff = CalculateCouplingCoefficient(I, J);
                        L[SUBDIAGONAL][I] = complex_t::fromReal(Coeff);
                        DiagSum += Coeff;
                    }

                    /// Right neighbour: (X + 1, Y), linear index I + 1.
                    if (X + 1 < GridSize)
                    {
                        const natural_t J = I + 1;
                        const real_t Coeff = CalculateCouplingCoefficient(I, J);
                        L[SUPERDIAGONAL][I] = complex_t::fromReal(Coeff);
                        DiagSum += Coeff;
                    }

                    /// Upper neighbour: (X, Y - 1), linear index I - GridSize.
                    if (Y > 0)
                    {
                        const natural_t J = I - GridSize;
                        const real_t Coeff = CalculateCouplingCoefficient(I, J);
                        L[LOWER_FAR][I] = complex_t::fromReal(Coeff);
                        DiagSum += Coeff;
                    }

                    /// Lower neighbour: (X, Y + 1), linear index I + GridSize.
                    if (Y + 1 < GridSize)
                    {
                        const natural_t J = I + GridSize;
                        const real_t Coeff = CalculateCouplingCoefficient(I, J);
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
