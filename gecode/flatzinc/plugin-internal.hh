/* Copyright: Mikael Zayenz Lagerkvist, 2026 */

#ifndef GECODE_FLATZINC_PLUGIN_INTERNAL_HH
#define GECODE_FLATZINC_PLUGIN_INTERNAL_HH

#include <gecode/flatzinc.hh>
#include <gecode/flatzinc/plugin.hh>
#include <memory>
#include <vector>

#ifdef GECODE_HAS_QT
namespace Gecode::FlatZinc {

    /// Owned call template and the declaration indexes used by both routes.
    struct PreparedBranchPlugin {
        std::unique_ptr<AST::Call> call;
        std::vector<int> ints, bools, sets, floats;
        BranchPlugin* plugin = nullptr;

        /// Invoke with a private mutable copy of the prepared call.
        GECODE_FLATZINC_EXPORT void invoke(BranchContext& context) const;
    };

    /// Validate, remap, and load a plugin without posting native actors.
    GECODE_FLATZINC_EXPORT std::shared_ptr<const PreparedBranchPlugin>
    prepare_branch_plugin(AST::Node* call, std::size_t ints, std::size_t bools, std::size_t sets, std::size_t floats);

} // namespace Gecode::FlatZinc
#endif
#endif

// STATISTICS: flatzinc-any
