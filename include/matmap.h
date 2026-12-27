#pragma once
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <array>
#include <cstring>

namespace HotCat
{
    /// @brief Loads and provides access to a spatial material map.
    ///
    /// Stores the material distribution, initial temperature field and
    /// heat source information of a square two-dimensional simulation grid.
    ///
    /// The material map is loaded from a binary MMAP file containing
    /// grid metadata followed by individual cell records.
    ///
    /// Each cell stores:
    /// - Material identifier.
    /// - Initial temperature encoded in IEEE 754 half-precision format.
    /// - Cell flags, including heat source information.
    /// - Heat source power in watts (IEEE 754 binary32).
    ///
    /// @tparam GridSize Number of cells along each dimension of the square grid.
    ///
    template<size_t GridSize>
    class MaterialMapFile
    {
    private:
        /// @brief Total number of cells in the spatial grid.
        static constexpr natural_t m_Cells = GridSize * GridSize;

        /// @brief Physical size of one grid cell [m].
        double m_CellSize{ 0.01 };

        /// @brief Material identifiers assigned to individual grid cells.
        std::array<uint8_t, m_Cells> m_MaterialIds{};

        /// @brief Initial temperature values assigned to individual grid cells [K].
        std::array<double, m_Cells> m_InitialTemperatures{};

        /// @brief Indicates whether individual cells contain a heat source.
        std::array<bool, m_Cells> m_IsHeatSource{};

        /// @brief Heat source power of individual cells [W].
        std::array<double, m_Cells> m_HeatPowers{};

#pragma pack(push, 1)

        /// @brief Binary header describing the MMAP file format.
        ///
        /// Contains the file signature, grid dimensions and physical
        /// cell size. Packing ensures a predictable binary representation.
        struct Header
        {
            /// @brief Four-byte file signature identifying the MMAP format.
            char Magic[4];

            /// @brief Number of cells along the horizontal dimension.
            uint16_t Width;

            /// @brief Number of cells along the vertical dimension.
            uint16_t Height;

            /// @brief Physical size of one grid cell [m].
            double CellSize;
        };

        /// @brief Binary representation of an individual grid cell.
        struct CellData
        {
            /// @brief Material identifier assigned to the cell.
            uint8_t MaterialId;

            /// @brief Initial temperature encoded as IEEE 754 binary16.
            uint16_t TemperatureBits;

            /// @brief Bit field containing cell-specific flags.
            /// Bit 0 indicates whether the cell contains a heat source.
            uint8_t Flags;

            /// @brief Heat source power [W], IEEE 754 binary32.
            float PowerW;
        };

#pragma pack(pop)

        static_assert(sizeof(Header) == 16, "Unexpected header size");
        static_assert(sizeof(CellData) == 8, "Unexpected cell record size");

        /// @brief Converts an IEEE 754 binary16 value to double precision.
        ///
        /// Preserves the numerical value, including subnormal numbers,
        /// signed zero, infinity and NaN.
        ///
        /// @param Input IEEE 754 binary16 bit representation.
        ///
        /// @return Corresponding double-precision floating-point value.
        ///
        static double fp16ToDouble(uint16_t Input)
        {
            uint32_t Sign = (Input >> 15) & 0x0001;
            uint32_t Exponent = (Input >> 10) & 0x001f;
            uint32_t Mantissa = Input & 0x03ff;

            if (Exponent == 0)
            {
                if (Mantissa == 0)
                {
                    return Sign ? -0.0 : 0.0;
                }

                while ((Mantissa & 0x0400) == 0)
                {
                    Mantissa <<= 1;
                    Exponent--;
                }

                Exponent++;
                Mantissa &= ~0x0400;
            }
            else if (Exponent == 31)
            {
                return Mantissa ? NAN : (Sign ? -INFINITY : INFINITY);
            }

            Exponent = Exponent + (127 - 15);
            Mantissa = Mantissa << 13;

            uint32_t Bits = (Sign << 31) | (Exponent << 23) | Mantissa;

            float Output;
            std::memcpy(&Output, &Bits, sizeof(Output));

            return static_cast<double>(Output);
        }

    public:
        /// @brief Loads a material map from a binary MMAP file.
        ///
        /// Reads the header and the material, initial temperature,
        /// heat source flag and heat power of every cell.
        ///
        /// @param FilePath Path to the binary MMAP file.
        ///
        /// @return True if the file was successfully loaded and validated;
        ///         false if the file cannot be opened, its header is invalid
        ///         or it is truncated.
        ///
        /// @note The file must contain a square grid matching the compile-time
        ///       GridSize parameter.
        ///
        /// @warning This implementation assumes that the binary file uses
        ///          the same byte order and floating-point representation
        ///          as the host platform.
        ///
        bool loadMatMap(const std::string& FilePath)
        {
            std::ifstream File(FilePath, std::ios::binary);

            if (!File.is_open())
            {
                return false;
            }

            Header HeaderData{};
            File.read(reinterpret_cast<char*>(&HeaderData), sizeof(Header));

            if (!File || std::string(HeaderData.Magic, 4) != "MMAP")
            {
                return false;
            }

            if (HeaderData.Width != GridSize ||
                HeaderData.Height != GridSize)
            {
                std::cerr << "Grid size mismatch! File: "
                    << HeaderData.Width << "x" << HeaderData.Height
                    << " Code: " << GridSize << "x" << GridSize
                    << std::endl;

                return false;
            }

            m_CellSize = HeaderData.CellSize;

            for (size_t I = 0; I < GridSize * GridSize; ++I)
            {
                CellData Cell{};

                File.read(reinterpret_cast<char*>(&Cell), sizeof(CellData));

                if (!File)
                {
                    return false;
                }

                m_MaterialIds[I] = Cell.MaterialId;
                m_InitialTemperatures[I] = fp16ToDouble(Cell.TemperatureBits);
                m_IsHeatSource[I] = (Cell.Flags & 1) != 0;
                m_HeatPowers[I] = m_IsHeatSource[I] ? Cell.PowerW : 0.0;
            }

            return true;
        }

        /// @brief Returns the physical size of one grid cell [m].
        [[nodiscard]] double getCellSize() const noexcept
        {
            return m_CellSize;
        }

        /// @brief Returns the material identifier at a row-major linear index.
        [[nodiscard]] material_id_t getMaterialId(natural_t Index) const noexcept
        {
            return m_MaterialIds[Index];
        }

        /// @brief Returns the material identifier at coordinate (X, Y).
        [[nodiscard]] material_id_t getMaterialId(
            natural_t X, natural_t Y) const noexcept
        {
            return m_MaterialIds[Y * GridSize + X];
        }

        /// @brief Returns the initial temperature [K] at a linear index.
        [[nodiscard]] real_t getInitialTemperature(natural_t Index) const noexcept
        {
            return m_InitialTemperatures[Index];
        }

        /// @brief Returns the initial temperature [K] at coordinate (X, Y).
        [[nodiscard]] real_t getInitialTemperature(
            natural_t X, natural_t Y) const noexcept
        {
            return m_InitialTemperatures[Y * GridSize + X];
        }

        /// @brief Checks whether the cell at a linear index is a heat source.
        [[nodiscard]] bool isHeatSourceCell(natural_t Index) const noexcept
        {
            return m_IsHeatSource[Index];
        }

        /// @brief Checks whether the cell at (X, Y) is a heat source.
        [[nodiscard]] bool isHeatSourceCell(
            natural_t X, natural_t Y) const noexcept
        {
            return m_IsHeatSource[Y * GridSize + X];
        }

        /// @brief Returns the heat source power [W] at a linear index.
        [[nodiscard]] real_t getHeatSourcePower(natural_t Index) const noexcept
        {
            return m_HeatPowers[Index];
        }

        /// @brief Returns the heat source power [W] at coordinate (X, Y).
        [[nodiscard]] real_t getHeatSourcePower(
            natural_t X, natural_t Y) const noexcept
        {
            return m_HeatPowers[Y * GridSize + X];
        }
    };
}