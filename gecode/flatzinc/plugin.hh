/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2010
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment:
 *     http://www.gecode.dev
 *
 *  Permission is hereby granted, free of charge, to any person obtaining
 *  a copy of this software and associated documentation files (the
 *  "Software"), to deal in the Software without restriction, including
 *  without limitation the rights to use, copy, modify, merge, publish,
 *  distribute, sublicense, and/or sell copies of the Software, and to
 *  permit persons to whom the Software is furnished to do so, subject to
 *  the following conditions:
 *
 *  The above copyright notice and this permission notice shall be
 *  included in all copies or substantial portions of the Software.
 *
 *  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 *  EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 *  MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 *  NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
 *  LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
 *  OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
 *  WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 */

#ifndef GECODE_FLATZINC_PLUGIN_HH
#define GECODE_FLATZINC_PLUGIN_HH

#include <gecode/int.hh>
#include <gecode/flatzinc/ast.hh>
#ifdef GECODE_HAS_SET_VARS
#include <gecode/set.hh>
#endif
#ifdef GECODE_HAS_FLOAT_VARS
#include <gecode/float.hh>
#endif

#ifdef GECODE_HAS_QT
#include <QtPlugin>

namespace Gecode::FlatZinc {
    /**
     * \brief Native variables borrowed during plugin posting
     *
     * Variable indexes in the call address these compact arrays, not FlatZinc
     * declaration tables. Repeated references share a slot; aliases can occupy
     * separate slots referring to the same native variable.
     */
    struct BranchContext {
        Space& home;
        const IntVarArgs& ints;
        const BoolVarArgs& bools;
#ifdef GECODE_HAS_SET_VARS
        const SetVarArgs& sets;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        const FloatVarArgs& floats;
#endif
    };

    /**
     * \brief Interface for branch plugins
     *
     * This interface has to be implemented as a Qt Plugin. It then
     * provides custom branch methods that can be loaded at runtime
     * from a FlatZinc file.
     *
     * In order to use a custom branching, add an annotation to the
     * FlatZinc solve item like the following:
     *
     * ::gecode_search(mybranch(some,arguments,x,y,z))
     *
     * This will load the plugin called mybranch and invoke its branch
     * method with the arguments encoded in an AST.
     * The context, its arrays, and the mutable call are borrowed only for this
     * synchronous invocation. Do not retain them. Posted actors must own their
     * NORMAL_VALUES native state. Each invocation receives a private call copy.
     * Plugin instances can be called concurrently; implementations must protect
     * any shared mutable external state. Module code stays loaded for actors
     * and callbacks used by search and native cloning.
     *
     * Gecode 7 uses interface version 2.0. Plugins post on the Model route's
     * native space through the context, and the call's variable indexes
     * address its compact arrays. Rebuild older plugins against this header.
     *
     * Qt resolves the plugin name using its library naming and search-path
     * conventions. Programmatic AST callers may supply an absolute module path.
     *
     * An example plugin can be found in the Gecode source tree under
     * gecode/flatzinc/exampleplugin.
     *
     */
    class GECODE_VTABLE_EXPORT BranchPlugin {
    public:
        /// Destructor
        virtual ~BranchPlugin() = default;
        /// The custom branch method that this plugin provides
        virtual void branch(BranchContext& context, AST::Call* call) = 0;
    };
} // namespace Gecode::FlatZinc
Q_DECLARE_INTERFACE(Gecode::FlatZinc::BranchPlugin, "org.gecode.FlatZinc.BranchPlugin/2.0");
#endif

#endif

// STATISTICS: flatzinc-any
