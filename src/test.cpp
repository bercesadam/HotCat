#include "hotcat.h"
#include "laplacian.h"
#include "neumann_bc.h"
#include "matmap.h"
#include "material_ini.h"
#include "hout_writer.h"
#include "alpha_mutator.h"
#include <algorithm>

int main()
{
	using namespace HotCat;

	constexpr natural_t N = 15;

	auto materials = loadMaterialsFromINI("C:\\Users\\User\\source\\repos\\bercesadam\\HotCat\\mmap_editor\\materials.ini");
	
	MaterialMapFile<N> grid;
	if (!grid.loadMatMap("D:\\test3.matmap"))
	{
		std::cerr << "Error loading material map file!" << std::endl;
		return -1;
	}

	HeatOutputWriter<N> writer("D:\\simulation.hout", grid.getCellSize());
	if (!writer.isOpen())
	{
		std::cerr << "Error initializing output file!" << std::endl;
		return -1;
	}

	DynamicMaterialMutator<N> Alpha(grid, materials);

	HeatField2D<N> Field;

	//fill temperatures from grid initial temperatures
	std::generate(Field.m_StateVector.begin(), Field.m_StateVector.end(), [&grid, i = 0]() mutable {
		return complex_t::fromReal(grid.getInitialTemperature(i++));
	});


	CNSolver<N> Solver;
	natural_t Frame = 0;

	writer.writeStep(Frame, Field);

	five_band_matrix_t<N> Laplacian{};	

	while (Frame < 500000)
	{
		Alpha.apply(Laplacian, Field);
		Solver.updateMatrices(Laplacian, 0.01);
		Field = Solver(Field);
		
		// Print 2d field vector to console
		if (Frame % 50 == 0)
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

			writer.writeStep(Frame, Field);
		}
		Frame++;
	}

	return 0;
}