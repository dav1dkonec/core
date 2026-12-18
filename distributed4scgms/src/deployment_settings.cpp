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

#include "deployment_settings.h"

#include <scgms/utils/string_utils.h>

#include <algorithm>
#include <charconv>
#include <cstdlib>

namespace
{
    bool parse_count(const std::string& text, size_t& out)
    {
        unsigned long long value = 0;
        const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (ec != std::errc{} || end != text.data() + text.size())
        {
            return false;
        }

        out = static_cast<size_t>(value);
        return true;
    }

    bool parse_positive(const std::string& text, double& out)
    {
        char* end = nullptr;
        out = std::strtod(text.c_str(), &end);
        return !text.empty() && end == text.c_str() + text.size() && out > 0;
    }

    std::optional<heterogeneity_policy> parse_policy(const std::string& text)
    {
        if (text == "by_population") return heterogeneity_policy::BY_POPULATION;
        if (text == "by_convergence") return heterogeneity_policy::BY_CONVERGENCE;
        if (text == "by_generations") return heterogeneity_policy::BY_GENERATIONS;
        return std::nullopt;
    }
}

std::optional<deployment_settings::TSettings> deployment_settings::Parse(const wchar_t* options, std::string& error)
{
    TSettings settings{};
    if (!options)
    {
        return settings;
    }

    const std::string text = Narrow_WString(options);
    for (size_t start = 0; start <= text.size();)
    {
        const size_t end = std::min(text.find(';', start), text.size());
        const std::string item = text.substr(start, end - start);
        start = end + 1;

        if (item.empty())
        {
            continue;
        }

        const size_t separator = item.find('=');
        if (separator == std::string::npos || separator == 0 || separator + 1 == item.size())
        {
            error = "'" + item + "' is not key=value";
            return std::nullopt;
        }

        const std::string key = item.substr(0, separator);
        const std::string value = item.substr(separator + 1);

        if (key == "controller_address")
        {
            if (value.find("://") == std::string::npos)
            {
                error = "controller_address lacks a transport prefix: " + value;
                return std::nullopt;
            }
            settings.controller_address = value;
        }
        else if (key == "expected_workers")
        {
            size_t workers = 0;
            if (!parse_count(value, workers) || workers == 0)
            {
                error = "expected_workers must be a whole number of at least one: " + value;
                return std::nullopt;
            }
            settings.expected_workers = workers;
        }
        else if (key == "cache_dir")
        {
            settings.cache_dir = value;
        }
        else if (key == "worker_connect_timeout_s")
        {
            double seconds = 0;
            if (!parse_positive(value, seconds))
            {
                error = "worker_connect_timeout_s must be a positive number of seconds: " + value;
                return std::nullopt;
            }
            settings.worker_connect_timeout_s = seconds;
        }
        else if (key == "cycle_count")
        {
            size_t cycles = 0;
            if (!parse_count(value, cycles) || cycles == 0)
            {
                error = "cycle_count must be a whole number of at least one: " + value;
                return std::nullopt;
            }
            settings.cycle_count = cycles;
        }
        else if (key == "stop_epsilon")
        {
            double epsilon = 0;
            if (!parse_positive(value, epsilon))
            {
                error = "stop_epsilon must be a positive relative improvement, e.g. 0.005: " + value;
                return std::nullopt;
            }
            settings.stop_epsilon = epsilon;
        }
        else if (key == "stop_window")
        {
            size_t window = 0;
            if (!parse_count(value, window))
            {
                error = "stop_window must be a whole number of generations, 0 turns it off: " + value;
                return std::nullopt;
            }
            settings.stop_window = window;
        }
        else if (key == "cycle_time_limit")
        {
            double seconds = 0;
            if (!parse_positive(value, seconds))
            {
                error = "cycle_time_limit must be a positive number of seconds: " + value;
                return std::nullopt;
            }
            settings.cycle_time_limit_s = seconds;
        }
        else if (key == "accept_peer_builds")
        {
            if (value != "true" && value != "false")
            {
                error = "accept_peer_builds must be true or false: " + value;
                return std::nullopt;
            }
            settings.accept_peer_builds = value == "true";
        }
        else if (key == "replan_each_cycle")
        {
            if (value != "true" && value != "false")
            {
                error = "replan_each_cycle must be true or false: " + value;
                return std::nullopt;
            }
            settings.replan_each_cycle = value == "true";
        }
        else if (key == "solvers")
        {
            std::vector<GUID> solvers;
            for (size_t from = 0; from <= value.size();)
            {
                const size_t to = std::min(value.find(',', from), value.size());
                bool ok = false;
                solvers.push_back(WString_To_GUID(Widen_String(value.substr(from, to - from)), ok));
                if (!ok)
                {
                    error = "solvers must be GUIDs separated by commas: " + value;
                    return std::nullopt;
                }
                from = to + 1;
            }
            settings.solvers = std::move(solvers);
        }
        else if (key == "heterogeneity_policy")
        {
            settings.policy = parse_policy(value);
            if (!settings.policy)
            {
                error = "heterogeneity_policy is by_population, by_convergence or by_generations: " + value;
                return std::nullopt;
            }
        }
        else
        {
            error = "unknown solver option '" + key + "'";
            return std::nullopt;
        }
    }

    return settings;
}

const char* deployment_settings::Policy_Name(const heterogeneity_policy policy)
{
    switch (policy)
    {
    case heterogeneity_policy::BY_POPULATION: return "by_population";
    case heterogeneity_policy::BY_CONVERGENCE: return "by_convergence";
    case heterogeneity_policy::BY_GENERATIONS: return "by_generations";
    }

    return "unknown";
}
