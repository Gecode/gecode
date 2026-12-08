/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment.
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
 */
namespace Gecode {

    /**
     * \defgroup FuncThrowModel Model exceptions
     * \ingroup FuncThrow
     *
     * Model reports wrong use of its interface with these exceptions, so
     * callers catching Gecode::Exception see them. Native %Int, %Float and
     * %Set exceptions are still thrown where they describe a native
     * contract (for example an empty variable domain), and memory exhaustion
     * propagates unchanged. Exceptions raised by user callbacks propagate
     * as thrown.
     */

    //@{
    /**
     * \brief %Exception: Base class for Model errors
     *
     * Unlike the fixed-size information of Gecode::Exception, what() returns
     * the complete message, which names the operation and the offending input.
     */
    class GECODE_MODEL_EXPORT ModelException : public Exception {
        /// Shared so that copying the exception cannot throw
        std::shared_ptr<const std::string> _message;

    protected:
        /// Initialize with failure \a kind and complete \a message
        ModelException(const char* kind, std::string message);

    public:
        /// Return the complete message
        const char* what() const noexcept override;
    };

    /// %Exception: Argument value or combination is not accepted
    class GECODE_MODEL_EXPORT ModelInvalidArgument : public ModelException {
    public:
        /// Initialize with \a message
        explicit ModelInvalidArgument(std::string message);
    };

    /**
     * \brief %Exception: Handle is uninitialized, belongs to an unrelated
     * model, or is unavailable where it is used
     *
     * Unavailable covers handles a callback did not declare as a dependency
     * and handles a compiled space does not retain.
     */
    class GECODE_MODEL_EXPORT ModelInvalidHandle : public ModelException {
    public:
        /// Initialize with \a message
        explicit ModelInvalidHandle(std::string message);
    };

    /// %Exception: Index or position is outside its valid range
    class GECODE_MODEL_EXPORT ModelOutOfRange : public ModelException {
    public:
        /// Initialize with \a message
        explicit ModelOutOfRange(std::string message);
    };

    /// %Exception: Value, size or index exceeds what Model can represent
    class GECODE_MODEL_EXPORT ModelLimitExceeded : public ModelException {
    public:
        /// Initialize with \a message
        explicit ModelLimitExceeded(std::string message);
    };

    /**
     * \brief %Exception: Operation is not available in the current state
     *
     * Examples are an empty compiled model, a missing objective, or reading
     * the value of an unassigned variable.
     */
    class GECODE_MODEL_EXPORT ModelInvalidState : public ModelException {
    public:
        /// Initialize with \a message
        explicit ModelInvalidState(std::string message);
    };
    //@}

} // namespace Gecode

// STATISTICS: model-any
