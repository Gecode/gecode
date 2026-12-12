%
%  Main authors:
%     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
%
%  Copyright:
%     Mikael Zayenz Lagerkvist, 2026
%
%  This file is part of Gecode, the generic constraint
%  development environment:
%     http://www.gecode.dev
%
%  Permission is hereby granted, free of charge, to any person obtaining
%  a copy of this software and associated documentation files (the
%  "Software"), to deal in the Software without restriction, including
%  without limitation the rights to use, copy, modify, merge, publish,
%  distribute, sublicense, and/or sell copies of the Software, and to
%  permit persons to whom the Software is furnished to do so, subject to
%  the following conditions:
%
%  The above copyright notice and this permission notice shall be
%  included in all copies or substantial portions of the Software.
%
%  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
%  EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
%  MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
%  NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
%  LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
%  OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
%  WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
%
%

include "gecode_schedule_cumulative_end.mzn";

% Stock on [horizon_start,horizon_end): initial_stock, minus consumption from
% each active source start, plus production from each active source end. A
% present source satisfies start+duration = end inside the horizon; present
% and member sources are active and have nonnegative amounts. Tied events
% take effect together. The stock lies in [lower,upper] over the horizon.
predicate gecode_schedule_stock_end(
  array[int] of var int: start,
  array[int] of var int: duration,
  array[int] of var int: end,
  array[int] of var int: consumption,
  array[int] of var int: production,
  array[int] of var bool: presence,
  array[int] of var bool: membership,
  int: initial_stock, int: horizon_start, int: horizon_end,
  int: lower, int: upper) =
  assert(index_set(start) = index_set(duration) /\
    index_set(start) = index_set(end) /\
    index_set(start) = index_set(consumption) /\
    index_set(start) = index_set(production) /\
    index_set(start) = index_set(presence) /\
    index_set(start) = index_set(membership),
    "gecode_schedule_stock_end: source array index sets must agree") /\
  assert(horizon_start < horizon_end /\ lower <= upper,
    "gecode_schedule_stock_end: invalid horizon or stock bounds") /\
  let {
    set of int: Source = index_set(start);
    % Event times inside the horizon; an absent source supplies horizon_start.
    array[Source] of var horizon_start..horizon_end: start_event =
      array1d(Source,
        [if presence[i] then start[i] else horizon_start endif | i in Source]);
    array[Source] of var horizon_start..horizon_end: end_event =
      array1d(Source,
        [if presence[i] then end[i] else horizon_start endif | i in Source]);
  } in
  forall(i in Source)(presence[i] ->
    (duration[i] >= 0 /\ start[i]+duration[i] = end[i] /\
     horizon_start <= start[i] /\ end[i] <= horizon_end)) /\
  forall(i in Source)(presence[i] /\ membership[i] ->
    (consumption[i] >= 0 /\ production[i] >= 0)) /\
  % Each source becomes two events that last until the horizon end.
  gecode_schedule_cumulative_end(
    [horizon_start] ++ array1d(start_event) ++ array1d(end_event),
    [horizon_end-horizon_start] ++ [horizon_end-start_event[i] | i in Source] ++
      [horizon_end-end_event[i] | i in Source],
    [horizon_end | i in 1..1+2*card(Source)],
    [initial_stock] ++ [-consumption[i] | i in Source] ++ array1d(production),
    [true] ++ array1d(presence) ++ array1d(presence),
    [true] ++ array1d(membership) ++ array1d(membership),
    horizon_start, horizon_end, lower, upper);
