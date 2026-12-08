# Native FlatZinc branch plugin

Gecode 7 uses `BranchPlugin/2.0`. Rebuild plugins against the new header,
replace the `FlatZincSpace&` parameter with `BranchContext&`, and use the call's
variable indexes to access the context's compact native arrays. The module
posts on the Model route's native Space.

`myplugin([x,b])` accepts an array of variables, including nested arrays,
aliases and repeated references. It branches on integers in descending order,
then Booleans, sets and floats when enabled. Compact arrays preserve the order
of first occurrence within each family. Repeated family/index references share
a slot; aliases may occupy separate slots for the same native variable. The
integer value callback runs during search. Literals and nested calls are
outside this example's argument contract.

The context, arrays and mutable AST are borrowed during posting. Actors must
copy the native handles and any other state they need. Each invocation gets a
private AST copy. Plugin instances may receive concurrent invocations, so shared
mutable external state needs synchronization. Module code remains loaded while
actors and callbacks can execute.

Build the example with the supported CMake build:

```sh
cmake -S . -B build/qt -DGECODE_ENABLE_QT=ON -DGECODE_ENABLE_GIST=OFF \
  -DBUILD_TESTING=ON -DCMAKE_PREFIX_PATH=/path/to/Qt
cmake --build build/qt --target gecode-flatzinc-myplugin fzn-gecode
```

For a named call such as the fixture, put the module in Qt's plugin search path
(`QT_PLUGIN_PATH`) or the executable directory. Programmatic AST callers may
use an absolute module path as the call identifier. Tests substitute the actual
CMake target path in the parsed AST and need no ambient plugin path. The
directory's `CMakeLists.txt` also builds the module on its own against an
installed shared Gecode with Qt, through `find_package(Gecode)`.
