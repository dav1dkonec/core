#pragma once

#include <pagmo/algorithm.hpp>
#include <pagmo/population.hpp>
#include <pagmo/s11n.hpp>
#include <scgms/rtl/SolverLib.h>

#include <boost/serialization/array.hpp>

#include <string>
#include <stdexcept>
#include <limits>
#include <vector>

#include "dll_visibility.h"

class DLL_PUBLIC uda_wrapper
{
public:
    explicit uda_wrapper(const GUID& solver_id, const size_t max_generations = 100000);

    // Must exist or else this class won't be recognized as Pagmo UDA
    uda_wrapper() = default;

    pagmo::population evolve(pagmo::population pop) const;

    std::string get_name() const;

    std::string get_extra_info() const;

    // Workers receive the solver inside a work unit and run it on their own SmartCGMS
    template <typename Archive>
    void serialize(Archive& ar, unsigned)
    {
        ar & m_solver_id.Data1;
        ar & m_solver_id.Data2;
        ar & m_solver_id.Data3;
        ar & boost::serialization::make_array(m_solver_id.Data4, sizeof(m_solver_id.Data4));
        ar & m_max_generations;
    }

private:
    GUID m_solver_id{};
    size_t m_max_generations{};
};

PAGMO_S11N_ALGORITHM_EXPORT_KEY(uda_wrapper)
