#include "hotcat.h"
#include "laplacian.h"
#include "neumann_bc.h"
#include "matmap.h"
#include "material_ini.h"
#include "hout_writer.h"
#include "alpha_mutator.h"
#include "heatsource.h"

#include <algorithm>

int main()
{
	using namespace HotCat;

	constexpr natural_t N = 21;

	auto materials = loadMaterialsFromINI("C:\\Users\\User\\source\\repos\\bercesadam\\HotCat\\mmap_editor\\materials.ini");

	MaterialMapFile<N> grid;
	if (!grid.loadMatMap("D:\\test4.matmap"))
	{
		std::cerr << "Error loading material map file!" << std::endl;
		return -1;
	}

	HeatOutputWriter<N> m_Writer("D:\\simulation.hout", grid.getCellSize());
	if (!m_Writer.isOpen())
	{
		std::cerr << "Error initializing output file!" << std::endl;
		return -1;
	}

	DynamicMaterialMutator<N> Alpha(grid, materials);
	HeatSourceProvider<N> HeatSources(grid, materials);

	HeatField2D<N> Field;

	//fill temperatures from grid initial temperatures
	std::generate(Field.m_StateVector.begin(), Field.m_StateVector.end(), [&grid, i = 0]() mutable {
		return complex_t::fromReal(grid.getInitialTemperature(i++));
	});


	CNSolver<N> Solver;
	natural_t Frame = 0;

	/***********************************/
	constexpr SI::Time TimeStep = 10_ms;
	constexpr SI::Time RenderInterval = 1_s;
	constexpr SI::Time TotalSimulationTime = 1000_s;

	SI::Time Timer{};
	SI::Time NextRenderTime = RenderInterval;
	/***********************************/

	// Write initial state to output
	m_Writer.writeStep(Frame, Field, Timer);

	five_band_matrix_t<N> Laplacian{};

	while (Timer <= TotalSimulationTime)
	{
		Alpha.apply(Laplacian, Field);
	
		HeatField2D<N> SourceRate{ complex_t::zero() };
		HeatSources.addTo(Field, SourceRate);

		HeatField2D<N> RhsDelta{ complex_t::zero() };
		const complex_t DtFactor = complex_t::fromReal(static_cast<real_t>(TimeStep));
		for (natural_t i = 0; i < N * N; ++i)
		{
			RhsDelta[i] = DtFactor * SourceRate[i];
		}
		
		Solver.updateMatrices(Laplacian, static_cast<real_t>(TimeStep));
		Field = Solver(Field, RhsDelta);

		if (Timer >= NextRenderTime)
		{
			m_Writer.writeStep(Frame, Field, Timer);
			std::cout << "Current simulation time: " << std::format("{:05.2f} s", static_cast<real_t>(Timer)) << std::endl;

			NextRenderTime += RenderInterval;
		}

		Timer += TimeStep;

		// Print 2d field vector to console
		/*
		if (Frame % 1000 == 0)
		{
			std::cout << "Frame: " << Frame << std::endl;

			for (natural_t y = 0; y < N; ++y)
			{
				for (natural_t x = 0; x < N; ++x)
				{
					std::cout << std::format("{:05.2f} ", Field[{x, y}].re);
				}
				std::cout << std::endl;
			}
			std::cout << "--------------------------------------" << std::endl;
		}*/
	}

	return 0;
}