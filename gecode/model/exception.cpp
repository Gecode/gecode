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

#include <gecode/model/core.hh>

#include <utility>

namespace Gecode {

    ModelException::ModelException(const char* kind, std::string message)
        : Exception("Model", kind), _message(std::make_shared<const std::string>(std::move(message))) {}

    const char*
    ModelException::what() const noexcept {
        return _message ? _message->c_str() : Exception::what();
    }

    ModelInvalidArgument::ModelInvalidArgument(std::string message)
        : ModelException("Invalid argument", std::move(message)) {}

    ModelInvalidHandle::ModelInvalidHandle(std::string message)
        : ModelException("Invalid handle", std::move(message)) {}

    ModelOutOfRange::ModelOutOfRange(std::string message) : ModelException("Out of range", std::move(message)) {}

    ModelLimitExceeded::ModelLimitExceeded(std::string message)
        : ModelException("Limit exceeded", std::move(message)) {}

    ModelInvalidState::ModelInvalidState(std::string message) : ModelException("Invalid state", std::move(message)) {}

} // namespace Gecode

// STATISTICS: model-any
