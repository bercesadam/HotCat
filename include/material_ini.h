#pragma once
#include "material.h"
#include <fstream>
#include <string>
#include <vector>

namespace HotCat
{
    inline std::vector<Material> loadMaterialsFromINI(const std::string& iniPath)
    {
        std::vector<Material> materials;
        std::ifstream file(iniPath);
        if (!file.is_open()) return materials;

        std::string line;
        Material currentMat;
        bool inSection = false;

        auto trim = [](std::string& s) {
            s.erase(0, s.find_first_not_of(" \t\r\n"));
            s.erase(s.find_last_not_of(" \t\r\n") + 1);
        };

        while (std::getline(file, line))
        {
            trim(line);
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;

            if (line[0] == '[' && line.back() == ']')
            {
                if (inSection) materials.push_back(currentMat);
                currentMat = Material();
                inSection = true;
                continue;
            }

            auto eqPos = line.find('=');
            if (eqPos != std::string::npos)
            {
                std::string key = line.substr(0, eqPos);
                std::string value = line.substr(eqPos + 1);
                trim(key); trim(value);

                if (key == "id") currentMat.m_Id = static_cast<material_id_t>(std::stoi(value));
                else if (key == "name") currentMat.m_Name = value;
                else if (key == "class") currentMat.m_MatState =
                    (value == "gas" ? MaterialState::Gas :
                        (value == "liquid" ? MaterialState::Liquid : MaterialState::Solid));
                else if (key == "pressure") currentMat.m_Pressure = static_cast<SI::Pressure>(std::stod(value));
                else if (key == "lambda") currentMat.m_Lambda = static_cast<SI::ThermalConductivity>(std::stod(value));
                else if (key == "density") currentMat.m_Density = static_cast<SI::Density>(std::stod(value));
                else if (key == "c") currentMat.m_C = static_cast<SI::SpecificHeatCapacity>(std::stod(value));
                else if (key == "emissivity") currentMat.m_Emissivity = static_cast<SI::Dimensionless>(std::stod(value));
            }
        }
        if (inSection)
        {
            materials.push_back(currentMat);
        }

        return materials;
    }
}