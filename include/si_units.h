#pragma once

#include <cmath>
#include <concepts>
#include <format>
#include <iostream>
#include <ratio>
#include <string>
#include <string_view>
#include <type_traits>

namespace SI
{
    using real_t = double;

    namespace detail
    {
        struct DimensionTag {};

        template <int L, int M, int T, int Temp>
        struct Dimension : DimensionTag
        {
            static constexpr int Length = L;
            static constexpr int Mass = M;
            static constexpr int Time = T;
            static constexpr int Temperature = Temp;
        };

        // Base Dimensions
        using DimDimensionless = Dimension<0, 0, 0, 0>;
        using DimLength = Dimension<1, 0, 0, 0>;       // m
        using DimArea = Dimension<2, 0, 0, 0>;         // m^2
        using DimVolume = Dimension<3, 0, 0, 0>;       // m^3
        using DimMass = Dimension<0, 1, 0, 0>;         // kg
        using DimTime = Dimension<0, 0, 1, 0>;         // s
        using DimTemperature = Dimension<0, 0, 0, 1>;  // K

        // Derived Dimensions (Heat Transfer & Thermodynamics)
        using DimDensity = Dimension<-3, 1, 0, 0>;
        using DimEnergy = Dimension<2, 1, -2, 0>;
        using DimPower = Dimension<2, 1, -3, 0>;
        using DimHeatFlux = Dimension<0, 1, -3, 0>;
        using DimThermalConductivity = Dimension<1, 1, -3, -1>;
        using DimSpecificHeatCapacity = Dimension<2, 0, -2, -1>;
        using DimVolumetricHeatCapacity = Dimension<-1, 1, -2, -1>;
        using DimHeatTransferCoef = Dimension<0, 1, -3, -1>;
        using DimVolumetricHeatGen = Dimension<-1, 1, -3, 0>;
        using DimPressure = Dimension<-1, 1, -2, 0>;

        // Reciprocal / Inverse Dimensions
        template <typename Dim>
        concept dimension_instance_t = std::derived_from<std::remove_cvref_t<Dim>, DimensionTag>;

        template <dimension_instance_t Dim>
        using DimReciprocal = Dimension<
            -Dim::Length,
            -Dim::Mass,
            -Dim::Time,
            -Dim::Temperature
        >;

        using DimInverseArea = DimReciprocal<DimArea>; // 1/m^2

        template <dimension_instance_t Dim>
        struct UnitSymbol
        {
            static std::string symbol()
            {
                if constexpr (std::is_same_v<Dim, DimDimensionless>)              return "";
                else if constexpr (std::is_same_v<Dim, DimLength>)                return "m";
                else if constexpr (std::is_same_v<Dim, DimArea>)                  return "m^2";
                else if constexpr (std::is_same_v<Dim, DimInverseArea>)           return "1/m^2";
                else if constexpr (std::is_same_v<Dim, DimVolume>)                return "m^3";
                else if constexpr (std::is_same_v<Dim, DimMass>)                  return "kg";
                else if constexpr (std::is_same_v<Dim, DimTime>)                  return "s";
                else if constexpr (std::is_same_v<Dim, DimTemperature>)           return "K";
                else if constexpr (std::is_same_v<Dim, DimDensity>)               return "kg/m^3";
                else if constexpr (std::is_same_v<Dim, DimEnergy>)                return "J";
                else if constexpr (std::is_same_v<Dim, DimPower>)                 return "W";
                else if constexpr (std::is_same_v<Dim, DimHeatFlux>)              return "W/m^2";
                else if constexpr (std::is_same_v<Dim, DimThermalConductivity>)   return "W/(m*K)";
                else if constexpr (std::is_same_v<Dim, DimSpecificHeatCapacity>) return "J/(kg*K)";
                else if constexpr (std::is_same_v<Dim, DimVolumetricHeatCapacity>) return "J/(m^3*K)";
                else if constexpr (std::is_same_v<Dim, DimHeatTransferCoef>)      return "W/(m^2*K)";
                else if constexpr (std::is_same_v<Dim, DimVolumetricHeatGen>)     return "W/m^3";
                else if constexpr (std::is_same_v<Dim, DimPressure>)              return "Pa";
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

        template <dimension_instance_t D1, dimension_instance_t D2>
        using DimMultiply = Dimension<
            D1::Length + D2::Length,
            D1::Mass + D2::Mass,
            D1::Time + D2::Time,
            D1::Temperature + D2::Temperature
        >;

        template <dimension_instance_t D1, dimension_instance_t D2>
        using DimDivide = Dimension<
            D1::Length - D2::Length,
            D1::Mass - D2::Mass,
            D1::Time - D2::Time,
            D1::Temperature - D2::Temperature
        >;

        template <dimension_instance_t Dim>
        class Quantity
        {
        public:
            using DimType = Dim;

            constexpr Quantity() : m_Value(0.0) {}

            constexpr explicit(!std::is_same_v<Dim, DimDimensionless>)
                Quantity(real_t Val)
                : m_Value(Val) {}

            [[nodiscard]] constexpr real_t value() const { return m_Value; }

            constexpr operator real_t() const
                requires std::is_same_v<Dim, DimDimensionless>
            {
                return m_Value;
            }

            constexpr Quantity operator+(const Quantity& Rhs) const { return Quantity(m_Value + Rhs.m_Value); }
            constexpr Quantity operator-(const Quantity& Rhs) const { return Quantity(m_Value - Rhs.m_Value); }
            constexpr Quantity& operator+=(const Quantity& Rhs) { m_Value += Rhs.m_Value; return *this; }
            constexpr Quantity& operator-=(const Quantity& Rhs) { m_Value -= Rhs.m_Value; return *this; }
            constexpr Quantity operator-() const { return Quantity(-m_Value); }
            constexpr Quantity operator*(real_t Scalar) const { return Quantity(m_Value * Scalar); }
            constexpr Quantity operator/(real_t Scalar) const { return Quantity(m_Value / Scalar); }
            constexpr auto operator<=>(const Quantity&) const = default;

            static std::string unit_symbol() { return UnitSymbol<Dim>::symbol(); }

        private:
            real_t m_Value;
        };

        template <dimension_instance_t Dim>
        constexpr Quantity<Dim> operator*(real_t Scalar, const Quantity<Dim>& Q) { return Q * Scalar; }

        template <dimension_instance_t Dim>
        constexpr Quantity<DimReciprocal<Dim>> operator/(real_t Scalar, const Quantity<Dim>& Q)
        {
            return Quantity<DimReciprocal<Dim>>(Scalar / Q.value());
        }

        template <dimension_instance_t Dim1, dimension_instance_t Dim2>
        constexpr Quantity<DimMultiply<Dim1, Dim2>> operator*(const Quantity<Dim1>& Lhs, const Quantity<Dim2>& Rhs)
        {
            return Quantity<DimMultiply<Dim1, Dim2>>(Lhs.value() * Rhs.value());
        }

        template <dimension_instance_t Dim1, dimension_instance_t Dim2>
        constexpr Quantity<DimDivide<Dim1, Dim2>> operator/(const Quantity<Dim1>& Lhs, const Quantity<Dim2>& Rhs)
        {
            return Quantity<DimDivide<Dim1, Dim2>>(Lhs.value() / Rhs.value());
        }
    } // namespace detail

    // Type Aliases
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

    // Reciprocal / Inverse Quantity Alias
    template <typename QuantityT>
        requires requires { typename QuantityT::DimType; }
    using Reciprocal = detail::Quantity<detail::DimReciprocal<typename QuantityT::DimType>>;

    using InverseArea = Reciprocal<Area>; // 1/m^2

    template <detail::dimension_instance_t Dim>
    constexpr detail::Quantity<detail::DimReciprocal<Dim>> reciprocal(const detail::Quantity<Dim>& Q)
    {
        return detail::Quantity<detail::DimReciprocal<Dim>>(real_t{ 1.0 } / Q.value());
    }

} // namespace SI

// Stream Output Operator Support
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

// User-Defined Literals (UDLs)
constexpr SI::Length operator""_m(long double Val) { return SI::Length(static_cast<SI::real_t>(Val)); }
constexpr SI::Length operator""_m(unsigned long long Val) { return SI::Length(static_cast<SI::real_t>(Val)); }
constexpr SI::Length operator""_cm(long double Val) { return SI::Length(static_cast<SI::real_t>(Val * 1e-2)); }
constexpr SI::Length operator""_cm(unsigned long long Val) { return SI::Length(static_cast<SI::real_t>(Val) * 1e-2); }
constexpr SI::Length operator""_mm(long double Val) { return SI::Length(static_cast<SI::real_t>(Val * 1e-3)); }
constexpr SI::Length operator""_mm(unsigned long long Val) { return SI::Length(static_cast<SI::real_t>(Val) * 1e-3); }

constexpr SI::Area operator""_m2(long double Val) { return SI::Area(static_cast<SI::real_t>(Val)); }
constexpr SI::InverseArea operator""_per_m2(long double Val) { return SI::InverseArea(static_cast<SI::real_t>(Val)); }
constexpr SI::InverseArea operator""_per_m2(unsigned long long Val) { return SI::InverseArea(static_cast<SI::real_t>(Val)); }

constexpr SI::Volume operator""_m3(long double Val) { return SI::Volume(static_cast<SI::real_t>(Val)); }
constexpr SI::Volume operator""_cm3(long double Val) { return SI::Volume(static_cast<SI::real_t>(Val * 1e-6)); }
constexpr SI::Volume operator""_cm3(unsigned long long Val) { return SI::Volume(static_cast<SI::real_t>(Val) * 1e-6); }

constexpr SI::Mass operator""_kg(long double Val) { return SI::Mass(static_cast<SI::real_t>(Val)); }
constexpr SI::Mass operator""_kg(unsigned long long Val) { return SI::Mass(static_cast<SI::real_t>(Val)); }
constexpr SI::Mass operator""_g(long double Val) { return SI::Mass(static_cast<SI::real_t>(Val * 1e-3)); }
constexpr SI::Mass operator""_g(unsigned long long Val) { return SI::Mass(static_cast<SI::real_t>(Val) * 1e-3); }

constexpr SI::Time operator""_s(long double Val) { return SI::Time(static_cast<SI::real_t>(Val)); }
constexpr SI::Time operator""_s(unsigned long long Val) { return SI::Time(static_cast<SI::real_t>(Val)); }
constexpr SI::Time operator""_ms(long double Val) { return SI::Time(static_cast<SI::real_t>(Val * 1e-3)); }
constexpr SI::Time operator""_ms(unsigned long long Val) { return SI::Time(static_cast<SI::real_t>(Val) * 1e-3); }

constexpr SI::Temperature operator""_K(long double Val) { return SI::Temperature(static_cast<SI::real_t>(Val)); }
constexpr SI::Temperature operator""_K(unsigned long long Val) { return SI::Temperature(static_cast<SI::real_t>(Val)); }
constexpr SI::Temperature operator""_degC(long double Val) { return SI::Temperature(static_cast<SI::real_t>(Val + 273.15)); }

constexpr SI::Power operator""_W(long double Val) { return SI::Power(static_cast<SI::real_t>(Val)); }
constexpr SI::Power operator""_W(unsigned long long Val) { return SI::Power(static_cast<SI::real_t>(Val)); }

constexpr SI::HeatFlux operator""_W_per_m2(long double Val) { return SI::HeatFlux(static_cast<SI::real_t>(Val)); }
constexpr SI::HeatFlux operator""_W_per_cm2(long double Val) { return SI::HeatFlux(static_cast<SI::real_t>(Val * 1e4)); }

constexpr SI::Density operator""_kg_per_m3(long double Val) { return SI::Density(static_cast<SI::real_t>(Val)); }
constexpr SI::Density operator""_g_per_cm3(long double Val) { return SI::Density(static_cast<SI::real_t>(Val * 1000.0)); }

constexpr SI::Pressure operator""_Pa(long double Val) { return SI::Pressure(static_cast<SI::real_t>(Val)); }
constexpr SI::ThermalConductivity operator""_W_per_mK(long double Val) { return SI::ThermalConductivity(static_cast<SI::real_t>(Val)); }
constexpr SI::SpecificHeatCapacity operator""_kJ_per_kgK(long double Val) { return SI::SpecificHeatCapacity(static_cast<SI::real_t>(Val * 1000.0)); }
constexpr SI::VolumetricHeatCapacity operator""_kJ_per_m3K(long double Val) { return SI::VolumetricHeatCapacity(static_cast<SI::real_t>(Val * 1000.0)); }

// C++20 std::formatter Specialization
template <typename Dim, typename CharT>
struct std::formatter<SI::detail::Quantity<Dim>, CharT> : std::formatter<double, CharT>
{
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
