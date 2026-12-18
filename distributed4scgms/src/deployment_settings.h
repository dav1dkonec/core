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

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <scgms/rtl/guid.h>

#include "distributed_solver.h"

// Deployment settings the console hands the solver through TSolver_Setup::solver_options, written
// as "key=value;key=value". Each one left out falls back to its environment variable, then a default.
namespace deployment_settings
{
    struct TSettings
    {
        std::optional<std::string> controller_address{};
        std::optional<size_t> expected_workers{};
        std::optional<std::string> cache_dir{};
        std::optional<double> worker_connect_timeout_s{};
        std::optional<heterogeneity_policy> policy{};
        // Cycles of the archipelago over the nodes; migrants move only between cycles
        std::optional<size_t> cycle_count{};
        // SmartCGMS solvers to run instead of RND MetaDE v2, the fastest node taking the first
        std::optional<std::vector<GUID>> solvers{};
        // Stopping point: relative improvement threshold and window in generations (0 turns it off)
        std::optional<double> stop_epsilon{};
        std::optional<size_t> stop_window{};
        // Longest cycle in seconds that by_convergence plans, by cutting generations
        std::optional<double> cycle_time_limit_s{};
        // Whether builds offered by workers for other platforms are served to other nodes
        std::optional<bool> accept_peer_builds{};
        // Whether every cycle's shares are planned from the rates the previous one measured
        std::optional<bool> replan_each_cycle{};
    };

    /**
     * Reads the options string. An unknown key or a value that cannot be read is an error rather
     * than a fallback, so that a typo does not run silently with the default.
     * @param options nullptr when the console passed none
     * @param error what is wrong, set only on failure
     * @return nothing on failure
     */
    std::optional<TSettings> Parse(const wchar_t* options, std::string& error);

    const char* Policy_Name(heterogeneity_policy policy);
}
