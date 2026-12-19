#pragma once
#include "hotcat.h"

namespace HotCat
{
	/// @brief Policy class for applying Neumann boundary conditions to a 2D Laplacian operator matrix.
	/// The Neumann boundary condition modifies the main diagonal of the Laplacian matrix
	/// to account for the reduced number of valid neighbors at the edges of the grid.
    template<natural_t GridSize>
    struct NeumannBC
    {
        static void apply(five_band_matrix_t<GridSize>& L)
        {
            for (natural_t y = 0; y < GridSize; ++y)
            {
                for (natural_t x = 0; x < GridSize; ++x)
                {
                    natural_t i = y * GridSize + x;
                    natural_t ValidNeighbours = 0;

					if (x > 0 || x < GridSize - 1 || y > 0 || y < GridSize - 1)
                    {
                        ValidNeighbours++;
                    }

					// Update the main diagonal entry for the current cell based on the number of valid neighbors,
					// instead of the default -4 to reflect the Neumann boundary condition.
                    L[MAINDIAGONAL][i] = complex_t::fromReal(-static_cast<real_t>(ValidNeighbours));
                }
            }
        }
    };
}