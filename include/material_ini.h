#pragma once
#include "material.h"
#include <vector>

namespace HotCat
{
    std::vector<Material> loadMaterialsFromINI(const std::string& iniPath)
    {
        std::vector<Material> materials;
        std::ifstream file(iniPath);
        if (!file.is_open()) return materials;

        std::string line, currentSection;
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

                if (key == "id") currentMat.id = std::stoi(value);
                else if (key == "name") currentMat.name = value;
                else if (key == "class") currentMat.matClass = (value == "gas" ? MaterialClass::Gas : MaterialClass::SolidOrLiquid);
                else if (key == "pressure") currentMat.pressure = std::stod(value);
                else if (key == "lambda") currentMat.lambda = std::stod(value);
                else if (key == "density") currentMat.density = std::stod(value);
                else if (key == "c") currentMat.c = std::stod(value);
            }
        }
        if (inSection)
        {
            materials.push_back(currentMat);
        }

        return materials;
    }
}