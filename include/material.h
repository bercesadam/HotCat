#pragma once
#include <string>

namespace HotCat
{
	enum class MaterialState
	{
		Solid,
		Liquid,
		Gas
	};

    struct Material
    {
        material_id_t m_Id{ 0 };
        std::string m_Name;
        MaterialState m_MatState;
        SI::Pressure m_Pressure{ 0.0 };
        SI::ThermalConductivity m_Lambda{ 0.0 };
        SI::Density m_Density{ 0.0 };
        SI::SpecificHeatCapacity m_C{ 0.0 };

        [[nodiscard]] bool isGas() const { return m_MatState == MaterialState::Gas; }
    };
}
