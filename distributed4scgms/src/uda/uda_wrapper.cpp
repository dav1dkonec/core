#include "uda_wrapper.h"

#include <pagmo/bfe.hpp>
#include <scgms/utils/string_utils.h>

#include "fitness_order.h"

#include <algorithm>

uda_wrapper::uda_wrapper(const GUID& solver_id, const size_t max_generations): m_solver_id(solver_id),
    m_max_generations(max_generations)
{
}

pagmo::population uda_wrapper::evolve(pagmo::population pop) const
{
    if (pop.size() == 0)
        return pop;

    auto& prob = pop.get_problem();
    const auto [lb, ub] = prob.get_bounds();
    const size_t problem_size = lb.size();

    // pagmo's champion and worst exist for one objective only, so the population is ranked here
    const size_t nobj = prob.get_nobj();
    const auto ranked = rank_best(pop.get_f(), nobj, pop.size());

    // Output buffer
    std::vector<double> solution = pop.get_x()[ranked.front()];

    // Hints best first: solvers seed from the first ones, a local method from hints[0] alone
    const auto& dvs = pop.get_x();
    std::vector<const double*> hint_ptrs;
    hint_ptrs.reserve(dvs.size());
    for (const size_t i : ranked)
        hint_ptrs.push_back(dvs[i].data());

    // Context passed to the SCGMS objective function as the data parameter
    struct TCtx
    {
        pagmo::problem* prob;
        size_t problem_size;
        // Spreads a batch over the cores when the problem allows concurrent fitness calls
        pagmo::bfe evaluator;
    };
    TCtx ctx{&prob, problem_size, pagmo::bfe{}};

    // Objective function - SCGMS calls this with batches of population individuals (solutions)
    auto objective = [](const void* data, const size_t count, const double* solutions,
                        double* const fitness) -> BOOL
    {
        const auto* ctx = reinterpret_cast<const TCtx*>(data);

        // An exception must not cross into the solver's library
        try
        {
            const pagmo::vector_double dvs(solutions, solutions + count * ctx->problem_size);
            const pagmo::vector_double fvs = ctx->evaluator(*ctx->prob, dvs);

            const size_t nf = ctx->prob->get_nf();
            for (size_t i = 0; i < count; ++i)
                std::copy_n(fvs.data() + i * nf, nf, fitness + i * solver::Maximum_Objectives_Count);
        }
        catch (const std::exception&)
        {
            return FALSE;
        }
        return TRUE;
    };

    solver::TSolver_Setup setup{
        problem_size, // number of parameters
        prob.get_nobj(), // number of objectives
        lb.data(), // lower bounds
        ub.data(), // upper bounds
        hint_ptrs.data(), // hints
        hint_ptrs.size(), // number of hints
        solution.data(), // output written here
        &ctx, // data for objective (see above)
        objective, // objective function (see above)
        nullptr, // no comparator
        m_max_generations,
        pop.size(),
        std::numeric_limits<double>::min()
    };

    // Solve
    solver::TSolver_Progress progress{ 0 };
    const HRESULT hr = solver::Solve_Generic(m_solver_id, setup, progress);
    if (!Succeeded(hr))
        throw std::runtime_error("solver::Solve_Generic failed");

    const pagmo::vector_double best_f = prob.fitness(solution);

    // Replace the worst individual - pagmo algorithms don't grow the population
    const auto worst_idx = ranked.back();
    if (default_better(fitness_view{best_f}.first(nobj), fitness_view{pop.get_f()[worst_idx]}.first(nobj)))
        pop.set_xf(worst_idx, solution, best_f);

    return pop;
}

// The controller keeps work rates per algorithm name, so each solver needs its own
std::string uda_wrapper::get_name() const
{
    return "SmartCGMS solver " + Narrow_WString(GUID_To_WString(m_solver_id));
}

std::string uda_wrapper::get_extra_info() const
{
    return "Wrapper for solver::Solve_Generic to be used as UDA on Pagmo problems\n"
        "max_generations : " + std::to_string(m_max_generations);
}

PAGMO_S11N_ALGORITHM_IMPLEMENT(uda_wrapper)

// Referenced by the worker's link options so that MSVC keeps the import; see CMakeLists.txt
extern "C" DLL_PUBLIC void uda_wrapper_link_anchor() {}
