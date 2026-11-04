/*
 *  Main authors:
 *     Jip J. Dekker <jip.dekker@monash.edu>
 *
 *  Contributing authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Jip J. Dekker, 2026
 */
#ifndef GECODE_FLATZINC_BLACKBOX_PROCESS_HH
#define GECODE_FLATZINC_BLACKBOX_PROCESS_HH

#include <string>
#include <thread>
#include <vector>

namespace Gecode { namespace FlatZinc {

    /**
     * \brief Platform process session used by the executable blackbox backend
     *
     * The layout must not depend on configuration macros: this header is
     * included both before and after the Gecode configuration header, and
     * every translation unit has to agree on where \a owner lives.
     */
    class BlackBoxProcessSession {
    protected:
        std::thread::id owner;
        BlackBoxProcessSession(void) : owner(std::this_thread::get_id()) {}

    public:
        virtual ~BlackBoxProcessSession(void) = default;
        bool
        owned_by_current_thread(void) const {
            return owner == std::this_thread::get_id();
        }
        virtual std::string exchange(const std::string& request) = 0;
    };

    /// Create the process implementation selected for the target platform.
    BlackBoxProcessSession* create_blackbox_process(const std::string& program, const std::vector<std::string>& args);

}} // namespace Gecode::FlatZinc

#endif

// STATISTICS: flatzinc-other
