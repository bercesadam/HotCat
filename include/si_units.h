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

namespace HotCat
{
    using real_t = double;

    /// @brief Compile-time representation of physical dimensions based on SI base units.
    /// @tparam L Length exponent (m).
    /// @tparam M Mass exponent (kg).
    /// @tparam T Time exponent (s).
    /// @tparam Temp Temperature exponent (K).
    template <int L, int M, int T, int Temp>
    struct Dimension
    {
        static constexpr int Length = L;
        static constexpr int Mass = M;
        static constexpr int Time = T;
        static constexpr int Temperature = Temp;
    };

    // --- Base Dimensions ---
    using DimDimensionless = Dimension<0, 0, 0, 0>;
    using DimLength = Dimension<1, 0, 0, 0>;  // m
    using DimArea = Dimension<2, 0, 0, 0>;  // m²
    using DimVolume = Dimension<3, 0, 0, 0>;  // m³
    using DimMass = Dimension<0, 1, 0, 0>;  // kg
    using DimTime = Dimension<0, 0, 1, 0>;  // s
    using DimTemperature = Dimension<0, 0, 0, 1>;  // K

    // --- Derived Dimensions (Heat Transfer & Thermodynamics) ---
    using DimDensity = Dimension<-3, 1, 0, 0>;   // kg/m³
    using DimEnergy = Dimension<2, 1, -2, 0>;   // J
    using DimPower = Dimension<2, 1, -3, 0>;   // W
    using DimHeatFlux = Dimension<0, 1, -3, 0>;   // W/m²
    using DimThermalConductivity = Dimension<1, 1, -3, -1>;  // W/(m·K)
    using DimSpecificHeatCapacity = Dimension<2, 0, -2, -1>;  // J/(kg·K)
    using DimHeatTransferCoef = Dimension<0, 1, -3, -1>;  // W/(m²·K)
    using DimVolumetricHeatGen = Dimension<-1, 1, -3, 0>;  // W/m³

    // ============================================================================
    // SI Unit String Generation
    // ============================================================================

    /// @brief Struct template for generating SI unit strings dynamically or statically.
    /// @tparam Dim Dimension type to represent as a human-readable symbol.
    template <typename Dim>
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
            else if constexpr (std::is_same_v<Dim, DimHeatTransferCoef>)      return "W/(m^2*K)";
            else if constexpr (std::is_same_v<Dim, DimVolumetricHeatGen>)     return "W/m^3";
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
    template <typename D1, typename D2>
    using DimMultiply = Dimension<
        D1::Length + D2::Length,
        D1::Mass + D2::Mass,
        D1::Time + D2::Time,
        D1::Temperature + D2::Temperature
    >;

    /// @brief Type alias for dimensional division (subtracts base dimension exponents).
    template <typename D1, typename D2>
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
    template <typename Dim>
    class Quantity
    {
    public:
        using DimType = Dim;

        /// @brief Default constructor initializing value to 0.0.
        constexpr Quantity() : Value(0.0) {}

        /// @brief Explicit constructor from a scalar raw value.
        /// @param Val Scalar value of the physical quantity.
        constexpr explicit Quantity(real_t Val) : Value(Val) {}

        /// @brief Retrieves the internal raw numerical value.
        /// @return Physical value as scalar.
        [[nodiscard]] constexpr real_t value() const { return Value; }

        /// @brief Addition operator for identical dimension types.
        constexpr Quantity operator+(const Quantity& Rhs) const { return Quantity(Value + Rhs.Value); }

        /// @brief Subtraction operator for identical dimension types.
        constexpr Quantity operator-(const Quantity& Rhs) const { return Quantity(Value - Rhs.Value); }

        /// @brief Compound addition assignment operator.
        constexpr Quantity& operator+=(const Quantity& Rhs) { Value += Rhs.Value; return *this; }

        /// @brief Compound subtraction assignment operator.
        constexpr Quantity& operator-=(const Quantity& Rhs) { Value -= Rhs.Value; return *this; }

        /// @brief Unary negation operator.
        constexpr Quantity operator-() const { return Quantity(-Value); }

        /// @brief Scalar right-multiplication.
        constexpr Quantity operator*(real_t Scalar) const { return Quantity(Value * Scalar); }

        /// @brief Scalar right-division.
        constexpr Quantity operator/(real_t Scalar) const { return Quantity(Value / Scalar); }

        /// @brief Three-way defaulted comparison operator for same physical quantity types.
        constexpr auto operator<=>(const Quantity&) const = default;

        /// @brief Obtains the SI symbol string of the physical quantity.
        static std::string unit_symbol() { return UnitSymbol<Dim>::symbol(); }

    private:
        real_t Value;
    };

    /// @brief Scalar left-multiplication operator.
    template <typename Dim>
    constexpr Quantity<Dim> operator*(real_t Scalar, const Quantity<Dim>& Q) { return Q * Scalar; }

    /// @brief Multiplication of two quantities producing a combined dimensional quantity.
    template <typename Dim1, typename Dim2>
    constexpr Quantity<DimMultiply<Dim1, Dim2>> operator*(const Quantity<Dim1>& Lhs, const Quantity<Dim2>& Rhs)
    {
        return Quantity<DimMultiply<Dim1, Dim2>>(Lhs.value() * Rhs.value());
    }

    /// @brief Division of two quantities producing a derived dimensional quantity.
    template <typename Dim1, typename Dim2>
    constexpr Quantity<DimDivide<Dim1, Dim2>> operator/(const Quantity<Dim1>& Lhs, const Quantity<Dim2>& Rhs)
    {
        return Quantity<DimDivide<Dim1, Dim2>>(Lhs.value() / Rhs.value());
    }

    // ============================================================================
    // Type Aliases for Common Physical Quantities
    // ============================================================================

    using Length = Quantity<DimLength>;
    using Area = Quantity<DimArea>;
    using Volume = Quantity<DimVolume>;
    using Mass = Quantity<DimMass>;
    using Time = Quantity<DimTime>;
    using Temperature = Quantity<DimTemperature>;
    using Density = Quantity<DimDensity>;
    using Energy = Quantity<DimEnergy>;
    using Power = Quantity<DimPower>;
    using HeatFlux = Quantity<DimHeatFlux>;
    using ThermalConductivity = Quantity<DimThermalConductivity>;
    using SpecificHeatCapacity = Quantity<DimSpecificHeatCapacity>;
    using HeatTransferCoef = Quantity<DimHeatTransferCoef>;
    using VolumetricHeatGen = Quantity<DimVolumetricHeatGen>;
    using Dimensionless = Quantity<DimDimensionless>;

    // ============================================================================
    // Stream Output Operator Support
    // ============================================================================

    /// @brief Output stream formatting operator for Quantity instances.
    /// @tparam Dim Physical dimension type.
    /// @param Os Target output stream.
    /// @param Q Quantity object to format and insert.
    /// @return Reference to target output stream.
    template <typename Dim>
    std::ostream& operator<<(std::ostream& Os, const Quantity<Dim>& Q)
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

    namespace literals
    {
        /// @brief User-Defined Literal for Length in meters (m).
        constexpr Length operator"" _m(long double Val) { return Length(static_cast<real_t>(Val)); }
        constexpr Length operator"" _m(unsigned long long Val) { return Length(static_cast<real_t>(Val)); }

        /// @brief User-Defined Literal for Length in centimeters (cm).
        constexpr Length operator"" _cm(long double Val) { return Length(static_cast<real_t>(Val * 1e-2)); }
        constexpr Length operator"" _cm(unsigned long long Val) { return Length(static_cast<real_t>(Val) * 1e-2); }

        /// @brief User-Defined Literal for Length in millimeters (mm).
        constexpr Length operator"" _mm(long double Val) { return Length(static_cast<real_t>(Val * 1e-3)); }
        constexpr Length operator"" _mm(unsigned long long Val) { return Length(static_cast<real_t>(Val) * 1e-3); }

        /// @brief User-Defined Literal for Area in square meters (m²).
        constexpr Area operator"" _m2(long double Val) { return Area(static_cast<real_t>(Val)); }

        /// @brief User-Defined Literal for Volume in cubic meters (m³).
        constexpr Volume operator"" _m3(long double Val) { return Volume(static_cast<real_t>(Val)); }

        /// @brief User-Defined Literal for Volume in cubic centimeters (cm³).
        constexpr Volume operator"" _cm3(long double Val) { return Volume(static_cast<real_t>(Val * 1e-6)); }
        constexpr Volume operator"" _cm3(unsigned long long Val) { return Volume(static_cast<real_t>(Val) * 1e-6); }

        /// @brief User-Defined Literal for Mass in kilograms (kg).
        constexpr Mass operator"" _kg(long double Val) { return Mass(static_cast<real_t>(Val)); }
        constexpr Mass operator"" _kg(unsigned long long Val) { return Mass(static_cast<real_t>(Val)); }

        /// @brief User-Defined Literal for Mass in grams (g).
        constexpr Mass operator"" _g(long double Val) { return Mass(static_cast<real_t>(Val * 1e-3)); }
        constexpr Mass operator"" _g(unsigned long long Val) { return Mass(static_cast<real_t>(Val) * 1e-3); }

        /// @brief User-Defined Literal for Time in seconds (s).
        constexpr Time operator"" _s(long double Val) { return Time(static_cast<real_t>(Val)); }
        constexpr Time operator"" _s(unsigned long long Val) { return Time(static_cast<real_t>(Val)); }

        /// @brief User-Defined Literal for Time in milliseconds (ms).
        constexpr Time operator"" _ms(long double Val) { return Time(static_cast<real_t>(Val * 1e-3)); }
        constexpr Time operator"" _ms(unsigned long long Val) { return Time(static_cast<real_t>(Val) * 1e-3); }

        /// @brief User-Defined Literal for Temperature in Kelvin (K).
        constexpr Temperature operator"" _K(long double Val) { return Temperature(static_cast<real_t>(Val)); }
        constexpr Temperature operator"" _K(unsigned long long Val) { return Temperature(static_cast<real_t>(Val)); }

        /// @brief User-Defined Literal for Temperature converting Degrees Celsius (°C) to Kelvin (K).
        constexpr Temperature operator"" _degC(long double Val) { return Temperature(static_cast<real_t>(Val + 273.15)); }

        /// @brief User-Defined Literal for Power in Watts (W).
        constexpr Power operator"" _W(long double Val) { return Power(static_cast<real_t>(Val)); }
        constexpr Power operator"" _W(unsigned long long Val) { return Power(static_cast<real_t>(Val)); }

        /// @brief User-Defined Literal for Heat Flux in W/m².
        constexpr HeatFlux operator"" _W_per_m2(long double Val) { return HeatFlux(static_cast<real_t>(Val)); }

        /// @brief User-Defined Literal for Heat Flux in W/cm².
        constexpr HeatFlux operator"" _W_per_cm2(long double Val) { return HeatFlux(static_cast<real_t>(Val * 1e4)); }

        /// @brief User-Defined Literal for Density in kg/m³.
        constexpr Density operator"" _kg_per_m3(long double Val) { return Density(static_cast<real_t>(Val)); }

        /// @brief User-Defined Literal for Density in g/cm³.
        constexpr Density operator"" _g_per_cm3(long double Val) { return Density(static_cast<real_t>(Val * 1000.0)); }

        /// @brief User-Defined Literal for Thermal Conductivity in W/(m·K).
        constexpr ThermalConductivity operator"" _W_per_mK(long double Val) { return ThermalConductivity(static_cast<real_t>(Val)); }

        /// @brief User-Defined Literal for Specific Heat Capacity in kJ/(kg·K).
        constexpr SpecificHeatCapacity operator"" _kJ_per_kgK(long double Val) { return SpecificHeatCapacity(static_cast<real_t>(Val * 1000.0)); }

    } // namespace literals
} // namespace HotCat

// ============================================================================
// C++20 std::formatter Specialization
// ============================================================================

/// @brief Standard library formatter specialization for HotCat::Quantity types.
/// @tparam Dim Physical dimension parameter.
/// @tparam CharT Character stream type (e.g. char, wchar_t).
template <typename Dim, typename CharT>
struct std::formatter<HotCat::Quantity<Dim>, CharT> : std::formatter<double, CharT>
{
    /// @brief Formats the internal numerical value using standard double format rules and appends unit symbol.
    /// @tparam FormatContext Stream context for formatting execution.
    /// @param Q Quantity object being formatted.
    /// @param Ctx Reference to output context.
    /// @return Output iterator pointing past the last written character.
    template <typename FormatContext>
    auto format(const HotCat::Quantity<Dim>& Q, FormatContext& Ctx) const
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