#pragma once
#include <array>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <cstdint>

namespace HotCat
{
    template<size_t GridSize>
    class HeatOutputWriter
    {
        static constexpr natural_t Cells = GridSize * GridSize;

#pragma pack(push, 1)
        struct Header
        {
            char magic[4];
            uint16_t width;
            uint16_t height;
            double cellSize;
        };
#pragma pack(pop)

        std::ofstream m_File{};
        double m_CellSize{ 0.01 };
        std::array<double, Cells> m_FrameBuffer{};

        void writeHeader()
        {
            Header header{};
            std::memcpy(header.magic, "HOUT", 4);
            header.width = static_cast<uint16_t>(GridSize);
            header.height = static_cast<uint16_t>(GridSize);
            header.cellSize = m_CellSize;

            m_File.write(reinterpret_cast<const char*>(&header), sizeof(Header));
        }

    public:
        explicit HeatOutputWriter(const std::string& filepath, double cellSize = 0.01)
            : m_CellSize(cellSize)
        {
            open(filepath, cellSize);
        }

        ~HeatOutputWriter()
        {
            close();
        }

        HeatOutputWriter(const HeatOutputWriter&) = delete;
        HeatOutputWriter& operator=(const HeatOutputWriter&) = delete;

        HeatOutputWriter(HeatOutputWriter&& other) noexcept
            : m_File(std::move(other.m_File))
            , m_CellSize(other.m_CellSize)
            , m_FrameBuffer(other.m_FrameBuffer)
        {}

        HeatOutputWriter& operator=(HeatOutputWriter&& other) noexcept
        {
            if (this != &other)
            {
                close();
                m_File = std::move(other.m_File);
                m_CellSize = other.m_CellSize;
                m_FrameBuffer = other.m_FrameBuffer;
            }
            return *this;
        }

        bool open(const std::string& filepath, double cellSize)
        {
            close();
            m_CellSize = cellSize;
            m_File.open(filepath, std::ios::binary | std::ios::trunc);
            if (!m_File.is_open())
            {
                std::cerr << "Error opening output file: " << filepath << std::endl;
                return false;
            }
            writeHeader();
            return m_File.good();
        }

        void close()
        {
            if (m_File.is_open())
            {
                m_File.flush();
                m_File.close();
            }
        }

        bool isOpen() const noexcept
        {
            return m_File.is_open() && m_File.good();
        }

        template<typename FieldType>
        bool writeStep(natural_t frameIndex, const FieldType& field, const SI::Time& simulationTime)
        {
            if (!isOpen())
            {
                return false;
            }

            for (natural_t y = 0; y < GridSize; ++y)
            {
                for (natural_t x = 0; x < GridSize; ++x)
                {
                    m_FrameBuffer[y * GridSize + x] = static_cast<double>(field[{x, y}].re);
                }
            }

            const uint64_t stepId = static_cast<uint64_t>(frameIndex);
			const double simTime = static_cast<double>(simulationTime);
            m_File.write(reinterpret_cast<const char*>(&stepId), sizeof(stepId));
			m_File.write(reinterpret_cast<const char*>(&simTime), sizeof(simTime));
            m_File.write(reinterpret_cast<const char*>(m_FrameBuffer.data()),
                static_cast<std::streamsize>(Cells * sizeof(double)));

            return m_File.good();
        }
    };
}
