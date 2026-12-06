#ifndef SUBMISSION_FEATURES_H
#define SUBMISSION_FEATURES_H

#include <atomic>

/**
 * The non-GitHub issue pipeline (player bug reports through SubmitIssueReport and the server's gap reports in the
 * submissions table) is OFF for now. This is the one switch; it is a code constant, not an ini setting. Turning it on
 * is a one-line commit: set it to true.
 *
 * Off means: SubmitIssueReport answers NOT_CONFIGURED, the gap sink writes nothing to the table, and listing the
 * issue or gap kinds returns nothing. Deck submissions are unaffected. (The gap recorder's own logging is unchanged.)
 */
constexpr bool kIssueReportPipelineEnabled = false;

namespace submission_features
{
/// -1 = use the constant; 0/1 = forced by a test.
inline std::atomic<int> &issuePipelineOverride()
{
    static std::atomic<int> value{-1};
    return value;
}
} // namespace submission_features

inline bool issueReportPipelineEnabled()
{
    const int forced = submission_features::issuePipelineOverride().load();
    return forced < 0 ? kIssueReportPipelineEnabled : forced != 0;
}

#endif
