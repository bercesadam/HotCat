#pragma once

#include <cmath>
#include <concepts>
#include <format>
#include <iostream>
#include <ratio>
#include <string>
#include <string_view>
#include <type_traits>


/// @file This file provides compile-time dimensional analysis and type-safe physical quantities.
///      It defines compile-time dimension tracking, unit conversions, automatic SI unit 
///      string generation, arithmetic operations on physical quantities, user-defined literals, 
///      and C++20 standard library formatting extensions.

namespace SI
{
    using real_t = double;

    namespace detail
    {
        /// @brief Tag for simple concept usage
		struct DimensionTag {};

        /// @brief Compile-time representation of physical dimensions based on SI base units.
        /// @tparam L Length exponent (m).
        /// @tparam M Mass exponent (kg).
        /// @tparam T Time exponent (s).
        /// @tparam Temp Temperature exponent (K).
        template <int L, int M, int T, int Temp>
		struct Dimension : DimensionTag
        {
            static constexpr int Length = L;
            static constexpr int Mass = M;
            static constexpr int Time = T;
            static constexpr int Temperature = Temp;
        };

		/// @group Base Dimensions
        /// {
        using DimDimensionless = Dimension<0, 0, 0, 0>;
        using DimLength = Dimension<1, 0, 0, 0>;  // m
        using DimArea = Dimension<2, 0, 0, 0>;  // m²
        using DimVolume = Dimension<3, 0, 0, 0>;  // m³
        using DimMass = Dimension<0, 1, 0, 0>;  // kg
        using DimTime = Dimension<0, 0, 1, 0>;  // s
        using DimTemperature = Dimension<0, 0, 0, 1>;  // K
        /// }

        // @group Derived Dimensions (Heat Transfer & Thermodynamics)
        /// {
        // Density
        using DimDensity = Dimension<-3, 1, 0, 0>;  // kg/m³

        // Energy, Work, Heat
        using DimEnergy = Dimension<2, 1, -2, 0>;  // J

        // Power, Heat flow rate
        using DimPower = Dimension<2, 1, -3, 0>;  // W

        // Heat flux (Heat flux density)
        using DimHeatFlux = Dimension<0, 1, -3, 0>;  // W/m²

        // Thermal conductivity 
        using DimThermalConductivity = Dimension<1, 1, -3, -1>;  // W/(m·K)

        // Specific heat capacity 
        using DimSpecificHeatCapacity = Dimension<2, 0, -2, -1>;  // J/(kg·K)

        // Volumetric heat capacity
        using DimVolumetricHeatCapacity = Dimension<-1, 1, -2, -1>;  // J/(m³·K)

        // Heat transfer coefficient
        using DimHeatTransferCoef = Dimension<0, 1, -3, -1>;  // W/(m²·K)

        // Volumetric heat generation rate
        using DimVolumetricHeatGen = Dimension<-1, 1, -3, 0>;  // W/m³

        // Pressure, Mechanical stress
        using DimPressure = Dimension<-1, 1, -2, 0>;  // Pa
        /// }

        template <typename T>
        concept dimension_instance_t = std::derived_from<std::remove_cvref_t<T>, DimensionTag>;

        // ============================================================================
        // SI Unit String Generation
        // ============================================================================

        /// @brief Struct template for generating SI unit strings dynamically or statically.
        /// @tparam Dim Dimension type to represent as a human-readable symbol.
        template <dimension_instance_t Dim>
        struct UnitSymbol
        {
            /// @brief Returns the SI unit symbol string for a given dimension type.
            /// @return std::string formatted SI symbol representation.
            static std::string symbol()
            {
                if constexpr (std::is_same_v<Dim, DimDimensionless>)          return "";
                else if constexpr (std::is_same_v<Dim, DimLength>)            return "m";
                else if constexpr (std::is_same_v<Dim, DimArea>)              return "m^2";
                else if constexpr (std::is_same_v<Dim, DimVolume>)            return "m^3";
                else if constexpr (std::is_same_v<Dim, DimMass>)              return "kg";
                else if constexpr (std::is_same_v<Dim, DimTime>)              return "s";
                else if constexpr (std::is_same_v<Dim, DimTemperature>)       return "K";
                else if constexpr (std::is_same_v<Dim, DimDensity>)           return "kg/m^3";
                else if constexpr (std::is_same_v<Dim, DimEnergy>)            return "J";
                else if constexpr (std::is_same_v<Dim, DimPower>)             return "W";
                else if constexpr (std::is_same_v<Dim, DimHeatFlux>)          return "W/m^2";
                else if constexpr (std::is_same_v<Dim, DimThermalConductivity>)   return "W/(m*K)";
                else if constexpr (std::is_same_v<Dim, DimSpecificHeatCapacity>) return "J/(kg*K)";
				else if constexpr (std::is_same_v<Dim, DimVolumetricHeatCapacity>) return "J/(m^3*K)";
                else if constexpr (std::is_same_v<Dim, DimHeatTransferCoef>)      return "W/(m^2*K)";
                else if constexpr (std::is_same_v<Dim, DimVolumetricHeatGen>)     return "W/m^3";
				else if constexpr (std::is_same_v<Dim, DimPressure>)             return "Pa";
                else
                {
                    std::string Res;
                    auto AppendUnit = [&](const char* Unit, int Exp) {
                        if (Exp == 0) return;
                        if (!Res.empty()) Res += "*";
                        Res += Unit;
                        if (Exp != 1)
                        {
                            Res += "^" + std::to_string(Exp);
                        }
                    };

                    AppendUnit("m", Dim::Length);
                    AppendUnit("kg", Dim::Mass);
                    AppendUnit("s", Dim::Time);
                    AppendUnit("K", Dim::Temperature);
                    return Res;
                }
            }
        };

        // ============================================================================
        // Dimensional Algebra Rules
        // ============================================================================

        /// @brief Type alias for dimensional multiplication (adds base dimension exponents).
        template <dimension_instance_t D1, dimension_instance_t D2>
        using DimMultiply = Dimension<
            D1::Length + D2::Length,
            D1::Mass + D2::Mass,
            D1::Time + D2::Time,
            D1::Temperature + D2::Temperature
        >;

        /// @brief Type alias for dimensional division (subtracts base dimension exponents).
        template <dimension_instance_t D1, dimension_instance_t D2>
        using DimDivide = Dimension<
            D1::Length - D2::Length,
            D1::Mass - D2::Mass,
            D1::Time - D2::Time,
            D1::Temperature - D2::Temperature
        >;

        // ============================================================================
        // Type-Safe Quantity Class
        // ============================================================================

        /// @brief Wrapper class representing a physical value coupled with its dimension type.
        /// @tparam Dim Dimension type governing the physical semantics of the value.
        template <dimension_instance_t Dim>
        class Quantity
        {
        public:
            using DimType = Dim;

            /// @brief Default constructor initializing value to 0.0.
            constexpr Quantity() : m_Value(0.0) {}

            /// @brief Explicit constructor from a scalar raw value.
            /// @param Val Scalar value of the physical quantity.
			/// @detail The constructor is explicit for all dimensions except dimensionless quantities,
            /// allowing implicit conversion for dimensionless types from real_t.
            constexpr explicit(!std::is_same_v<Dim, DimDimensionless>)
                Quantity(real_t Val)
                : m_Value(Val) {}

            /// @brief Retrieves the internal raw numerical value.
            /// @return Physical value as scalar.
            [[nodiscard]] constexpr real_t value() const { return m_Value; }

            /// @brief Implicit conversion to real_t for dimensionless quantities only.
            constexpr operator real_t() const
                requires std::is_same_v<Dim, DimDimensionless>
            {
                return m_Value;
            }

            /// @brief Addition operator for identical dimension types.
            constexpr Quantity operator+(const Quantity& Rhs) const { return Quantity(m_Value + Rhs.m_Value); }

            /// @brief Subtraction operator for identical dimension types.
            constexpr Quantity operator-(const Quantity& Rhs) const { return Quantity(m_Value - Rhs.m_Value); }

            /// @brief Compound addition assignment operator.
            constexpr Quantity& operator+=(const Quantity& Rhs) { m_Value += Rhs.m_Value; return *this; }

            /// @brief Compound subtraction assignment operator.
            constexpr Quantity& operator-=(const Quantity& Rhs) { m_Value -= Rhs.m_Value; return *this; }

            /// @brief Unary negation operator.
            constexpr Quantity operator-() const { return Quantity(-m_Value); }

            /// @brief Scalar right-multiplication.
            constexpr Quantity operator*(real_t Scalar) const { return Quantity(m_Value * Scalar); }

            /// @brief Scalar right-division.
            constexpr Quantity operator/(real_t Scalar) const { return Quantity(m_Value / Scalar); }

            /// @brief Three-way defaulted comparison operator for same physical quantity types.
            constexpr auto operator<=>(const Quantity&) const = default;

            /// @brief Obtains the SI symbol string of the physical quantity.
            static std::string unit_symbol() { return UnitSymbol<Dim>::symbol(); }

        private:
            real_t m_Value;
        };

        /// @brief Scalar left-multiplication operator.
        template <dimension_instance_t Dim>
        constexpr Quantity<Dim> operator*(real_t Scalar, const Quantity<Dim>& Q) { return Q * Scalar; }

        /// @brief Multiplication of two quantities producing a combined dimensional quantity.
        template <dimension_instance_t Dim1, dimension_instance_t Dim2>
        constexpr Quantity<DimMultiply<Dim1, Dim2>> operator*(const Quantity<Dim1>& Lhs, const Quantity<Dim2>& Rhs)
        {
            return Quantity<DimMultiply<Dim1, Dim2>>(Lhs.value() * Rhs.value());
        }

        /// @brief Division of two quantities producing a derived dimensional quantity.
        template <dimension_instance_t Dim1, dimension_instance_t Dim2>
        constexpr Quantity<DimDivide<Dim1, Dim2>> operator/(const Quantity<Dim1>& Lhs, const Quantity<Dim2>& Rhs)
        {
            return Quantity<DimDivide<Dim1, Dim2>>(Lhs.value() / Rhs.value());
        }
	} // namespace detail

    // ============================================================================
    // Type Aliases for Common Physical Quantities
    // ============================================================================

    using Length = detail::Quantity<detail::DimLength>;
    using Area = detail::Quantity<detail::DimArea>;
    using Volume = detail::Quantity<detail::DimVolume>;
    using Mass = detail::Quantity<detail::DimMass>;
    using Time = detail::Quantity<detail::DimTime>;
    using Temperature = detail::Quantity<detail::DimTemperature>;
    using Density = detail::Quantity<detail::DimDensity>;
    using Energy = detail::Quantity<detail::DimEnergy>;
    using Power = detail::Quantity<detail::DimPower>;
    using HeatFlux = detail::Quantity<detail::DimHeatFlux>;
    using ThermalConductivity = detail::Quantity<detail::DimThermalConductivity>;
    using SpecificHeatCapacity = detail::Quantity<detail::DimSpecificHeatCapacity>;
	using VolumetricHeatCapacity = detail::Quantity<detail::DimVolumetricHeatCapacity>;
    using HeatTransferCoef = detail::Quantity<detail::DimHeatTransferCoef>;
    using VolumetricHeatGen = detail::Quantity<detail::DimVolumetricHeatGen>;
	using Pressure = detail::Quantity<detail::DimPressure>;
    using Dimensionless = detail::Quantity<detail::DimDimensionless>;

    } // namespace SI
    // ============================================================================
    // Stream Output Operator Support
    // ============================================================================

    /// @brief Output stream formatting operator for Quantity instances.
    /// @tparam Dim Physical dimension type.
    /// @param Os Target output stream.
    /// @param Q Quantity object to format and insert.
    /// @return Reference to target output stream.
    template <typename Dim>
    std::ostream& operator<<(std::ostream& Os, const SI::detail::Quantity<Dim>& Q)
    {
        Os << Q.value();
        std::string Unit = Q.unit_symbol();
        if (!Unit.empty())
        {
            Os << " " << Unit;
        }
        return Os;
    }

    // ============================================================================
    // User-Defined Literals (UDLs)
    // ============================================================================

    /// @brief User-Defined Literal for Length in meters (m).
    constexpr SI::Length operator""_m(long double Val) { return SI::Length(static_cast<SI::real_t>(Val)); }
    constexpr SI::Length operator""_m(unsigned long long Val) { return SI::Length(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Length in centimeters (cm).
    constexpr SI::Length operator""_cm(long double Val) { return SI::Length(static_cast<SI::real_t>(Val * 1e-2)); }
    constexpr SI::Length operator""_cm(unsigned long long Val) { return SI::Length(static_cast<SI::real_t>(Val) * 1e-2); }

    /// @brief User-Defined Literal for Length in millimeters (mm).
    constexpr SI::Length operator""_mm(long double Val) { return SI::Length(static_cast<SI::real_t>(Val * 1e-3)); }
    constexpr SI::Length operator""_mm(unsigned long long Val) { return SI::Length(static_cast<SI::real_t>(Val) * 1e-3); }

    /// @brief User-Defined Literal for Area in square meters (m²).
    constexpr SI::Area operator""_m2(long double Val) { return SI::Area(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Volume in cubic meters (m³).
    constexpr SI::Volume operator""_m3(long double Val) { return SI::Volume(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Volume in cubic centimeters (cm³).
    constexpr SI::Volume operator""_cm3(long double Val) { return SI::Volume(static_cast<SI::real_t>(Val * 1e-6)); }
    constexpr SI::Volume operator""_cm3(unsigned long long Val) { return SI::Volume(static_cast<SI::real_t>(Val) * 1e-6); }

    /// @brief User-Defined Literal for Mass in kilograms (kg).
    constexpr SI::Mass operator""_kg(long double Val) { return SI::Mass(static_cast<SI::real_t>(Val)); }
    constexpr SI::Mass operator""_kg(unsigned long long Val) { return SI::Mass(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Mass in grams (g).
    constexpr SI::Mass operator""_g(long double Val) { return SI::Mass(static_cast<SI::real_t>(Val * 1e-3)); }
    constexpr SI::Mass operator""_g(unsigned long long Val) { return SI::Mass(static_cast<SI::real_t>(Val) * 1e-3); }

    /// @brief User-Defined Literal for Time in seconds (s).
    constexpr SI::Time operator""_s(long double Val) { return SI::Time(static_cast<SI::real_t>(Val)); }
    constexpr SI::Time operator""_s(unsigned long long Val) { return SI::Time(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Time in milliseconds (ms).
    constexpr SI::Time operator""_ms(long double Val) { return SI::Time(static_cast<SI::real_t>(Val * 1e-3)); }
    constexpr SI::Time operator""_ms(unsigned long long Val) { return SI::Time(static_cast<SI::real_t>(Val) * 1e-3); }

    /// @brief User-Defined Literal for Temperature in Kelvin (K).
    constexpr SI::Temperature operator""_K(long double Val) { return SI::Temperature(static_cast<SI::real_t>(Val)); }
    constexpr SI::Temperature operator""_K(unsigned long long Val) { return SI::Temperature(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Temperature converting Degrees Celsius (°C) to Kelvin (K).
    constexpr SI::Temperature operator""_degC(long double Val) { return SI::Temperature(static_cast<SI::real_t>(Val + 273.15)); }

    /// @brief User-Defined Literal for Power in Watts (W).
    constexpr SI::Power operator""_W(long double Val) { return SI::Power(static_cast<SI::real_t>(Val)); }
    constexpr SI::Power operator""_W(unsigned long long Val) { return SI::Power(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Heat Flux in W/m².
    constexpr SI::HeatFlux operator""_W_per_m2(long double Val) { return SI::HeatFlux(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Heat Flux in W/cm².
    constexpr SI::HeatFlux operator""_W_per_cm2(long double Val) { return SI::HeatFlux(static_cast<SI::real_t>(Val * 1e4)); }

    /// @brief User-Defined Literal for Density in kg/m³.
    constexpr SI::Density operator""_kg_per_m3(long double Val) { return SI::Density(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Density in g/cm³.
    constexpr SI::Density operator""_g_per_cm3(long double Val) { return SI::Density(static_cast<SI::real_t>(Val * 1000.0)); }

	/// @brief User-Defined Literal for Pressure in Pascals (Pa).
	constexpr SI::Pressure operator""_Pa(long double Val) { return SI::Pressure(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Thermal Conductivity in W/(m·K).
    constexpr SI::ThermalConductivity operator""_W_per_mK(long double Val) { return SI::ThermalConductivity(static_cast<SI::real_t>(Val)); }

    /// @brief User-Defined Literal for Specific Heat Capacity in kJ/(kg·K).
    constexpr SI::SpecificHeatCapacity operator""_kJ_per_kgK(long double Val) { return SI::SpecificHeatCapacity(static_cast<SI::real_t>(Val * 1000.0)); }

	/// @brief User-Defined Literal for Volumetric Heat Capacity in kJ/(m³·K).
	constexpr SI::VolumetricHeatCapacity operator""_kJ_per_m3K(long double Val) { return SI::VolumetricHeatCapacity(static_cast<SI::real_t>(Val * 1000.0)); }

// ============================================================================
// C++20 std::formatter Specialization
// ============================================================================

/// @brief Standard library formatter specialization for HotCat::Quantity types.
/// @tparam Dim Physical dimension parameter.
/// @tparam CharT Character stream type (e.g. char, wchar_t).
template <typename Dim, typename CharT>
struct std::formatter<SI::detail::Quantity<Dim>, CharT> : std::formatter<double, CharT>
{
    /// @brief Formats the internal numerical value using standard double format rules and appends unit symbol.
    /// @tparam FormatContext Stream context for formatting execution.
    /// @param Q Quantity object being formatted.
    /// @param Ctx Reference to output context.
    /// @return Output iterator pointing past the last written character.
    template <typename FormatContext>
    auto format(const SI::detail::Quantity<Dim>& Q, FormatContext& Ctx) const
    {
        auto Out = std::formatter<double, CharT>::format(Q.value(), Ctx);

        std::string Unit = Q.unit_symbol();
        if (!Unit.empty())
        {
            *Out++ = ' ';
            for (char C : Unit)
            {
                *Out++ = C;
            }
        }
        return Out;
    }
};