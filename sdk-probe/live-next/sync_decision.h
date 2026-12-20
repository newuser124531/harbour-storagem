#pragma once

namespace mf { namespace sync {
enum class Decision { None, Compare, Download, Upload, Conflict };

inline Decision backup(bool cloud, bool known, bool localChanged, bool cloudChanged)
{
    if (!known) return cloud ? Decision::Compare : Decision::Upload;
    if (!cloud || cloudChanged) return Decision::Conflict;
    return localChanged ? Decision::Upload : Decision::None;
}

inline Decision decide(bool local, bool cloud, bool baseline, bool localChanged,
                       bool cloudChanged, bool camera)
{
    if (camera) return local && !cloud && !baseline ? Decision::Upload : Decision::None;
    if (!local && !cloud) return Decision::None;
    if (!baseline) {
        if (local && cloud) return Decision::Compare;
        return local ? Decision::Upload : Decision::Download;
    }
    // A missing side can be an intentional deletion. Keep the remaining copy.
    if (!local || !cloud) return Decision::Conflict;
    if (localChanged && cloudChanged) return Decision::Compare;
    if (localChanged) return Decision::Upload;
    if (cloudChanged) return Decision::Download;
    return Decision::None;
}
}}
