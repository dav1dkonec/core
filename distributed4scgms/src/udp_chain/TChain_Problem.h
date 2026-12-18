#pragma once

#include "../CRemap.h"
#include "../TUdpParams.h"
#include "TChain_Event.h"

#include "udp_base.h"
#include <scgms/rtl/FilterLib.h>
#include <scgms/utils/string_utils.h>

#include <any>
#include <atomic>
#include <mutex>
#include <stack>
#include <string>
#include <vector>

#include <pagmo/s11n.hpp>
#include <boost/serialization/export.hpp>

// Location of one optimized parameter; applied to the configuration before every evaluation.
struct TChain_Patch_Target
{
    // Index of the filter within the optimizing body, not within the whole chain.
    size_t filter_index{};
    std::wstring parameter_name{};
    // Where this filter's slice starts in the candidate vector, and how long it is.
    size_t offset{};
    size_t count{};

private:
    friend class boost::serialization::access;

    // The name travels narrowed: a text archive writes a wstring as raw wchar_t, 2 bytes on
    // Windows and 4 elsewhere. Parameter names are ini keys, so ASCII survives this intact.
    template <typename Archive>
    void save(Archive& ar, const unsigned) const
    {
        const std::string name = Narrow_WString(parameter_name);
        ar & filter_index;
        ar & name;
        ar & offset;
        ar & count;
    }

    template <typename Archive>
    void load(Archive& ar, const unsigned)
    {
        std::string name;
        ar & filter_index;
        ar & name;
        ar & offset;
        ar & count;
        parameter_name = Widen_String(name);
    }

    BOOST_SERIALIZATION_SPLIT_MEMBER()
};

//#############################################################################################
//# TChain_Problem - Pagmo-style UDP that evaluates a SmartCGMS filter chain
//#############################################################################################
// Holds the optimizing part of the chain as ini content together with the events emitted by the
// preceding filters, and rebuilds the chain in whichever process calls fitness(). Required
// because TSolver_Setup::objective is only valid in the optimizer's process.
class TChain_Problem : public udp_base
{
    CRemap mRemap;
    TUdpParamsSerializable mParams{};

    // Optimizing body of the chain, as produced by Save_To_Memory().
    std::string mBody_Ini{};
    // Output of the filters that precede the body. Replayed once per candidate. Identical for
    // every work unit, so it is not serialized; only mDataset_Key travels and the events are
    // fetched once per process through udp_base::required_blob_key().
    std::vector<TChain_Event> mEvents{};
    std::string mDataset_Key{};
    std::vector<TChain_Patch_Target> mPatch_Targets{};

    // Pool of built configurations, reused across evaluations. Not serialized; the entries
    // belong to the evaluating process.
    mutable std::mutex mPool_Guard{};
    mutable std::stack<scgms::SPersistent_Filter_Chain_Configuration> mPool{};

    // Report each diagnostic once; fitness() runs thousands of times.
    mutable std::atomic<bool> mFailure_Reported{false};
    mutable std::atomic<bool> mShape_Reported{false};

    // One NaN is an unevaluable candidate; a whole run of them is a misconfigured node.
    mutable std::atomic<size_t> mHarvests{0};
    mutable std::atomic<size_t> mNon_Finite{0};

public:
    TChain_Problem();
    TChain_Problem(const TChain_Problem& other);
    TChain_Problem& operator=(const TChain_Problem& other);

    pagmo::vector_double fitness(const pagmo::vector_double& x) const override;
    // Concurrent calls share the pool, so pagmo's batch evaluation need not copy the problem per thread
    pagmo::thread_safety get_thread_safety() const override { return pagmo::thread_safety::constant; }
    std::pair<pagmo::vector_double, pagmo::vector_double> get_bounds() const override;
    pagmo::vector_double::size_type get_nobj() const override;
    std::string get_name() const override;

    std::string required_blob_key() const override;
    bool has_required_blob() const override;
    void accept_blob(const std::vector<std::byte>& blob) override;
    // Signals take the first approximator any library offers, and without one evaluate to NaN silently
    void check_ready() const override;

    // REQUIRED by udp_base
    std::string get_lib_file_name() override;

    // Filled by the controller before the problem is handed to the solver.
    void Set_Body(std::string bodyIni, std::vector<TChain_Event> events,
                  std::vector<TChain_Patch_Target> patchTargets);
    void Set_Params(const TUdpParamsSerializable& params);

    // Deep-copies the description; the source is only valid for the duration of the solver call.
    // datasetKey names the blob the events were registered under by the adapter.
    void Set_From(const solver::TOptimizing_Problem& problem, std::string datasetKey);

private:
    // Takes a configuration from the pool or builds one, then writes the candidate into it.
    scgms::SPersistent_Filter_Chain_Configuration Pop_Configuration(const double* solution) const;
    void Push_Configuration(scgms::SPersistent_Filter_Chain_Configuration configuration) const;

    // Without this a node that cannot build the chain just returns NaN for every candidate.
    void Report_Failure(const std::string& stage) const;
    void Report_Failure(const std::string& stage, refcnt::Swstr_list& errors) const;
    static void Report(const std::string& message);
    // Counts whether a harvest gave all objectives finite
    void Note_Metric(bool finite) const;

    // Evaluates the midpoint of the bounds, so two nodes can be compared on one candidate.
    void Report_Reference_Metric() const;

    //####################################
    //# BOOST SERIALIZE
    //####################################
    friend class boost::serialization::access;

    template <typename Archive>
    void save(Archive& ar, unsigned) const
    {
        boost::serialization::void_cast_register<TChain_Problem, udp_base>();

        ar << mRemap;
        ar << mParams;
        ar << mBody_Ini;
        ar << mDataset_Key;
        ar << mPatch_Targets;
    }

    template <typename Archive>
    void load(Archive& ar, unsigned)
    {
        boost::serialization::void_cast_register<TChain_Problem, udp_base>();

        ar >> mRemap;
        ar >> mParams;
        ar >> mBody_Ini;
        ar >> mDataset_Key;
        ar >> mPatch_Targets;

        // Each target's slice must lie within the expanded candidate; written so that it cannot overflow
        const size_t n = mRemap.full_size();
        for (const auto& target : mPatch_Targets)
        {
            if (target.count > n || target.offset > n - target.count)
                throw std::runtime_error("TChain_Problem: received a patch target outside the parameter vector");
        }
    }

    BOOST_SERIALIZATION_SPLIT_MEMBER()
};

extern "C" void run_after_load();

extern "C" TChain_Problem* allocator(const std::any& params);

extern "C" void deleter(TChain_Problem* ptr);

extern "C" TChain_Problem* cloner(const TChain_Problem* other);

BOOST_CLASS_EXPORT_KEY(TChain_Problem)
