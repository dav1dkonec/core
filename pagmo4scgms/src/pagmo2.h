/**
 * SmartCGMS - continuous glucose monitoring and controlling framework
 * https://diabetes.zcu.cz/
 *
 * Copyright (c) since 2018 University of West Bohemia.
 *
 * Contact:
 * diabetes@mail.kiv.zcu.cz
 * Medical Informatics, Department of Computer Science and Engineering
 * Faculty of Applied Sciences, University of West Bohemia
 * Univerzitni 8, 301 00 Pilsen
 * Czech Republic
 * 
 * 
 * Purpose of this software:
 * This software is intended to demonstrate work of the diabetes.zcu.cz research
 * group to other scientists, to complement our published papers. It is strictly
 * prohibited to use this software for diagnosis or treatment of any medical condition,
 * without obtaining all required approvals from respective regulatory bodies.
 *
 * Especially, a diabetic patient is warned that unauthorized use of this software
 * may result into severe injure, including death.
 *
 *
 * Licensing terms:
 * Unless required by applicable law or agreed to in writing, software
 * distributed under these license terms is distributed on an "AS IS" BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *
 * a) Without a specific agreement, you are not authorized to make or keep any copies of this file.
 * b) For any use, especially commercial use, you must contact us and obtain specific terms and conditions 
 *    for the use of the software.
 * c) When publishing any derivative work or results obtained using this software, you agree to cite the following paper:
 *    Tomas Koutny and Martin Ubl, "SmartCGMS as a Testbed for a Blood-Glucose Level Prediction and/or 
 *    Control Challenge with (an FDA-Accepted) Diabetic Patient Simulation", Procedia Computer Science,  
 *    Volume 177, pp. 354-362, 2020
 */

#pragma once

#include <scgms/rtl/SolverLib.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <mutex>
#include <numeric>
#include <tuple>
#include <vector>

#if !defined(PAGMO_WITH_EIGEN3)
#define PAGMO_WITH_EIGEN3
#endif

#include <pagmo/types.hpp>
#include <pagmo/algorithm.hpp>
#include <pagmo/bfe.hpp>
#include <pagmo/population.hpp>
#include <pagmo/problem.hpp>
#include <pagmo/rng.hpp>
#include <pagmo/utils/generic.hpp>
#include <pagmo/utils/multi_objective.hpp>

#include <pagmo/algorithms/pso.hpp>
#include <pagmo/algorithms/sade.hpp>
#include <pagmo/algorithms/de1220.hpp>
#include <pagmo/algorithms/bee_colony.hpp>
#include <pagmo/algorithms/cmaes.hpp>
#include <pagmo/algorithms/xnes.hpp>
#include <pagmo/algorithms/pso_gen.hpp>
#include <pagmo/algorithms/ihs.hpp>
#include <pagmo/algorithms/nsga2.hpp>
#include <pagmo/algorithms/moead.hpp>
#include <pagmo/algorithms/maco.hpp>
#include <pagmo/algorithms/nspso.hpp>


namespace pagmo2
{
	enum class NPagmo_Algo
	{
		PSO,
		SADE,
		DE1220,
		ABC,
		CMAES,
		xNES,
		GPSO,
		IHS,
		NSGA2,
		MOEAD,
		MACO,
		NSPSO
	};


	class CRemap
	{
	protected:
		pagmo::vector_double mRemapped_solution, mRemapped_Lower, mRemapped_Upper;
		//must be initialized to the default solution as only the remapped elements will be replaced	
		std::vector<size_t> mDimension_Remap;
		const solver::TSolver_Setup mSetup = solver::Default_Solver_Setup;

	public:
		CRemap(const solver::TSolver_Setup& setup) : mSetup(setup)
		{
			for (size_t i = 0; i < mSetup.problem_size; i++)
			{
				if (mSetup.lower_bound[i] != mSetup.upper_bound[i])
				{
					mDimension_Remap.push_back(i);
					mRemapped_Lower.push_back(mSetup.lower_bound[i]);
					mRemapped_Upper.push_back(mSetup.upper_bound[i]);
				}
			}
		}


		std::vector<double> Expand_Solution(const pagmo::vector_double& x) const
		{
			std::vector<double> solution{mSetup.lower_bound, mSetup.lower_bound + mSetup.problem_size};
			for (size_t i = 0; i < x.size(); i++)
			{
				solution[mDimension_Remap[i]] = std::min(mRemapped_Upper[i], std::max(x[i], mRemapped_Lower[i]));
			}

			return solution;
		}

		pagmo::vector_double Reduce_Solution(const double* solution)
		{
			pagmo::vector_double result;

			for (size_t i = 0; i < mDimension_Remap.size(); i++)
				result.push_back(solution[mDimension_Remap[i]]);

			return result;
		}

		std::pair<pagmo::vector_double, pagmo::vector_double> get_bounds() const
		{
			return {mRemapped_Lower, mRemapped_Upper};
		}

		size_t problem_size() const
		{
			return mDimension_Remap.size();
		}
	};


	class TProblem
	{
	protected:
		const solver::TSolver_Setup& mSetup;
		const CRemap mRemap;

	protected:
		solver::TSolver_Progress mVoid_Progress = solver::Null_Solver_Progress;
		//just because Pagmo insists on default ctor
		solver::TSolver_Progress& mProgress;

	public:
		//	https ://esa.github.io/pagmo2/docs/cpp/problem.html#classpagmo_1_1problem
		//	a UDP must also be default, copy and move constructible.

		TProblem(const solver::TSolver_Setup& setup, solver::TSolver_Progress& progress) : mSetup(setup), mRemap(setup),
			mProgress(progress)
		{
		}

		TProblem() :
			mSetup(solver::Default_Solver_Setup), mRemap(solver::Default_Solver_Setup), mProgress(mVoid_Progress)
		{
			//should not never occur, but default ctor is just required					
		};

		TProblem(const TProblem& other) :
			mSetup(other.mSetup), mRemap(other.mRemap), mProgress(other.mProgress)
		{
		}

		// One objective call for the whole batch, so that the objective can spread it over the cores
		pagmo::vector_double batch_fitness(const pagmo::vector_double& dvs) const
		{
			assert(mSetup.problem_size>0);

			const size_t dim = mRemap.problem_size();
			const size_t count = dvs.size() / dim;

			std::vector<double> solutions;
			solutions.reserve(count * mSetup.problem_size);
			for (size_t i = 0; i < count; i++)
			{
				const auto first = dvs.begin() + static_cast<std::ptrdiff_t>(i * dim);
				const auto solution = mRemap.Expand_Solution(pagmo::vector_double(first, first + static_cast<std::ptrdiff_t>(dim)));
				solutions.insert(solutions.end(), solution.begin(), solution.end());
			}

			//mSetup.objective may expect all the solver::TFitness; should it fail, they remain set to nan
			std::vector<double> fitness(count * solver::Maximum_Objectives_Count, std::numeric_limits<double>::quiet_NaN());
			mSetup.objective(mSetup.data, count, solutions.data(), fitness.data());

			//pagmo expects the actual objective count
			pagmo::vector_double result;
			result.reserve(count * mSetup.objectives_count);
			for (size_t i = 0; i < count; i++)
			{
				const auto first = fitness.begin() + static_cast<std::ptrdiff_t>(i * solver::Maximum_Objectives_Count);
				result.insert(result.end(), first, first + static_cast<std::ptrdiff_t>(mSetup.objectives_count));
			}
			return result;
		}

		pagmo::vector_double fitness(const pagmo::vector_double& x) const
		{
			return batch_fitness(x);
		}

		std::pair<pagmo::vector_double, pagmo::vector_double> get_bounds() const
		{
			return mRemap.get_bounds();
		}

		pagmo::vector_double::size_type get_nobj() const
		{
			return mSetup.objectives_count;
		}
	};
}


template <pagmo2::NPagmo_Algo mAlgo>
class CPagmo2
{
protected:
	solver::TSolver_Setup mSetup;

protected:
	pagmo2::CRemap mRemap;

protected:
	template <typename TSolver>
	std::tuple<bool, pagmo::vector_double> Execute_Solver(solver::TSolver_Progress& progress, TSolver solver)
	{
		pagmo::problem prob{pagmo2::TProblem{mSetup, progress}};

		//algorithms that support it evaluate each generation as one batch
		if constexpr (requires { solver.set_bfe(pagmo::bfe{}); })
			solver.set_bfe(pagmo::bfe{});
		pagmo::algorithm algo{std::move(solver)};
		algo.set_verbosity(0/*10*/);

		//one population on all cores; at least 8 and divisible by 4, as some algorithms require
		const size_t population_size = std::max(static_cast<size_t>(8), (mSetup.population_size + 3) / 4 * 4);

		//the hints first, random individuals for the rest, all evaluated as one batch
		const size_t nx = prob.get_nx(), nf = prob.get_nf();
		const size_t hint_count = std::min(mSetup.hint_count, population_size);
		pagmo::vector_double dvs;
		dvs.reserve(population_size * nx);
		for (size_t i = 0; i < hint_count; i++)
		{
			const auto hint = mRemap.Reduce_Solution(mSetup.hints[i]);
			dvs.insert(dvs.end(), hint.begin(), hint.end());
		}

		pagmo::detail::random_engine_type random_engine(pagmo::random_device::next());
		const auto random = pagmo::batch_random_decision_vector(prob, population_size - hint_count, random_engine);
		dvs.insert(dvs.end(), random.begin(), random.end());

		const auto fvs = pagmo::bfe{}(prob, dvs);
		pagmo::population population{prob};
		for (size_t i = 0; i < population_size; i++)
			population.push_back(pagmo::vector_double(dvs.begin() + static_cast<std::ptrdiff_t>(i * nx), dvs.begin() + static_cast<std::ptrdiff_t>((i + 1) * nx)),
			                     pagmo::vector_double(fvs.begin() + static_cast<std::ptrdiff_t>(i * nf), fvs.begin() + static_cast<std::ptrdiff_t>((i + 1) * nf)));

		population = algo.evolve(population);

		//with a single-objective, we could just call get_champion_x
		//but this code works with both single- and multi-objective
		const auto& all_solutions = population.get_x();
		const auto& all_fitnesses = population.get_f();

		std::vector<size_t> indexes(all_solutions.size());
		std::iota(indexes.begin(), indexes.end(), 0);

		if (mSetup.objectives_count > 1)
		{
			std::vector<double> scalar_fitnesses;
			for (size_t j = 0; j < all_fitnesses.size(); j++)
				scalar_fitnesses.push_back(solver::Solution_Distance(mSetup.objectives_count, all_fitnesses[j]));
			std::sort(indexes.begin(), indexes.end(), [&](const size_t a, const size_t b)
			{
				return scalar_fitnesses[a] < scalar_fitnesses[b];
			});
		}
		else
			std::sort(indexes.begin(), indexes.end(), [&](const size_t a, const size_t b)
			{
				return all_fitnesses[a][0] < all_fitnesses[b][0];
			});

		return {true, mRemap.Expand_Solution(all_solutions[indexes[0]])};
	}

public:
	CPagmo2(const solver::TSolver_Setup& setup) : mSetup(solver::Check_Default_Parameters(setup, 100'000, 100)),
	                                              mRemap(setup)
	{
		//
	};

	bool Solve(solver::TSolver_Progress& progress)
	{
		pagmo::vector_double champion_x(mRemap.problem_size(), std::numeric_limits<double>::quiet_NaN());
		bool succeeded = false;

		switch (mAlgo)
		{
		case pagmo2::NPagmo_Algo::PSO: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::pso{static_cast<unsigned int>(mSetup.max_generations)});
			break;
		case pagmo2::NPagmo_Algo::SADE: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::sade{static_cast<unsigned int>(mSetup.max_generations), 2, 1, mSetup.tolerance});
			break;
		case pagmo2::NPagmo_Algo::DE1220: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::de1220{
					static_cast<unsigned int>(mSetup.max_generations), pagmo::de1220_statics<void>::allowed_variants, 1,
					mSetup.tolerance
				});
			break;
		case pagmo2::NPagmo_Algo::ABC: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::bee_colony{static_cast<unsigned int>(mSetup.max_generations)});
			break;
		case pagmo2::NPagmo_Algo::CMAES: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::cmaes{
					static_cast<unsigned int>(mSetup.max_generations), -1.0, -1.0, -1.0, -1.0, 0.5, mSetup.tolerance
				});
			break;
		case pagmo2::NPagmo_Algo::xNES: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::xnes{
					static_cast<unsigned int>(mSetup.max_generations), -1.0, -1.0, -1.0, -1.0, mSetup.tolerance
				});
			break;
		case pagmo2::NPagmo_Algo::GPSO: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::pso_gen{static_cast<unsigned int>(mSetup.max_generations)});
			break;

		case pagmo2::NPagmo_Algo::IHS: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::ihs{static_cast<unsigned int>(mSetup.max_generations)});
			break;
		case pagmo2::NPagmo_Algo::NSGA2: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::nsga2{static_cast<unsigned int>(mSetup.max_generations)});
			break;
		case pagmo2::NPagmo_Algo::MOEAD: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::moead{static_cast<unsigned int>(mSetup.max_generations), "random"});
			break;
		case pagmo2::NPagmo_Algo::MACO: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::maco{static_cast<unsigned int>(mSetup.max_generations)});
			break;
		case pagmo2::NPagmo_Algo::NSPSO: std::tie<bool, pagmo::vector_double>(succeeded, champion_x) = Execute_Solver(
				progress, pagmo::nspso{static_cast<unsigned int>(mSetup.max_generations)});
			break;

		default:
			succeeded = false;
			break;
		}

		if (succeeded)
			std::copy(champion_x.begin(), champion_x.end(), mSetup.solution);

		return succeeded;
	}
};
