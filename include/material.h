#pragma once
#include <string>

namespace HotCat
{
	enum class MaterialClass
	{
		SolidOrLiquid,
		Gas
	};

    struct Material
    {
        int id{ 0 };
        std::string name;
        MaterialClass matClass;
        double pressure{ 0.0 };
        double lambda{ 0.0 };
        double density{ 0.0 };
        double c{ 0.0 };

        [[nodiscard]] bool isGas() const { return matClass == MaterialClass::Gas; }
    };
}
