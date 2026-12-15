# MathAnalysisCalculator Architecture

## Purpose and status

This document describes the current repository and the recommended architecture for an initial working product. The architecture is a design target, not a description of features that have already been implemented.

The product goal is an interactive mathematical workbench, conceptually similar to GeoGebra or MATLAB: users enter functions, inspect their graphs, and apply mathematical-analysis operations. The long-term analysis algorithms are not part of the MVP.

## Current repository

The repository contains two largely independent applications:

| Area | Current state |
| --- | --- |
| `CppEnvironment` | CMake C++23 project with a console analysis executable and a separate integer-matrix determinant executable. |
| `CppEnvironment/derivativesEngine` | Expression AST, recursive-descent parser, symbolic differentiator, AST printer, simplifier, and a C ABI shared-library entry point. The AST owns its children with `std::unique_ptr`. |
| `CsEnvironment/Frontend` | .NET 10 Blazor Interactive Server app with a minimal expression/variable form connected to native symbolic differentiation. |
| `CsEnvironment/Frontend/src` | Older placeholder `Function` and `FunctionQuery` types; new code should use the documented `Application` and `Domain` folders. |
| Tests | CTest covers native API success, parse errors, unsupported operations, and output-buffer behavior. No managed test project exists yet. |
| Integration | The first C++/Blazor derivative slice is connected through P/Invoke. Numeric evaluation, plotting, and numerical analysis solvers are not implemented. |

The parser currently recognizes `x`, `y`, `z`, and `u`, numeric literals, arithmetic operators, parentheses, unary minus, and `sin`, `cos`, `exp`, and `log`. The differentiator covers several common rules, with variable-base and variable-exponent powers not fully supported. The matrix determinant program is separate from the expression engine and should remain outside the MVP unless a later feature needs it.

The native library currently exposes differentiation only. Build it before building the .NET app; the frontend project copies the resulting shared library and any MinGW runtime DLL into the app output. The console entry point still differentiates with respect to `u`, while the web form lets the user choose a variable.

## MVP definition

The first release should demonstrate a complete, reliable path through the product:

1. Enter and edit one or more expressions in a workspace.
2. Parse an expression and report syntax or domain errors clearly.
3. Evaluate the expression numerically.
4. Plot a one-variable function over a configurable interval with pan, zoom, and hover.
5. Select a variable and display its symbolic first derivative.

For an initial graph, vary `x` over the selected interval and let the user provide fixed values for any other variables. Do not claim that the MVP can solve arbitrary extrema problems or find every root.

### MVP non-goals

- Finding and classifying all stationary points for arbitrary functions.
- Implementing a general nonlinear equation solver.
- Persistent accounts, cloud workspaces, database storage, or collaboration.
- Embedding a Python runtime in the production application.
- Implementing a complete GeoGebra- or MATLAB-equivalent environment.
- Supporting every mathematical notation or symbolic simplification rule.

## Recommended architecture

```text
Blazor interactive workbench
  - expression list and editor
  - derivative/result panel
  - graph component
          |
C# application services and DTOs
          | P/Invoke
Native C ABI wrapper
          |
C++ expression library
  - parser and owned AST
  - evaluator
  - symbolic differentiation
  - simplification and formatting
```

### Frontend directory structure

Use the existing Blazor project as the frontend root. New frontend code should follow this layout:

```text
CsEnvironment/Frontend/
  Application/
    Abstractions/       # Engine and application-facing interfaces
    Contracts/          # Requests and results passed between app layers
    Services/           # Use cases and workspace orchestration
  Components/
    Layout/             # Existing app shell and navigation
    Pages/              # Existing routable pages; Home hosts the workbench
    Workspace/
      Expressions/      # Expression input and expression list
      Plot/             # Plot component and plot-specific models
      Results/          # Derivative and analysis result presentation
      Shared/           # Reusable workbench controls
  Domain/
    Expressions/        # Expression and variable concepts
    Workspace/          # Workspace state and plot settings
  Infrastructure/
    Engine/
      Native/           # P/Invoke adapter and SafeHandle implementation
    Plotting/            # Plot configuration and JS interop coordination
  wwwroot/
    js/                 # Small JavaScript modules called via IJSRuntime
  app.css               # Existing global styles; component styles stay colocated
```

The directories are intentionally initialized before their implementations. Add files only as each layer is implemented; do not put UI markup in `Application` or native calls in Razor components. Keep the existing `Components/Layout`, `Components/Pages`, app startup, and static assets in place. The current lowercase `src/Models` and `src/Services` contain unused placeholders; do not add new code there. Migrate or remove those placeholders when their real domain and application contracts are introduced.

### Blazor frontend

Keep the current .NET 10 Blazor Interactive Server application for the MVP. It provides a quick route to a working web UI while keeping the C++ engine on the server side. Organize the workspace around:

- An algebra/input panel listing expressions and their results.
- A central Cartesian plot area.
- A result panel for a selected expression, derivative, and errors.
- A workspace model that holds the current expressions, selected variables, fixed values, plot range, and visibility/style settings.

Keep per-user workspace state scoped to the Blazor circuit. Avoid a singleton mutable workspace shared by all connected users. The browser should handle drawing and interactions; the C# application layer should coordinate calculations and turn engine results into UI-facing models.

### C# application and interop layer

Introduce an engine abstraction (for example, `IExpressionEngine`) and a native implementation. Use ordinary C# request/result models at this boundary; do not make Razor components responsible for P/Invoke details.

The native adapter should:

- Translate engine status codes and error messages into explicit application results.
- Own native expression handles through `SafeHandle` or an equivalent deterministic disposal pattern.
- Batch plot samples in a single native call rather than crossing the interop boundary once per point.
- Keep expression handles and workspace state isolated between users.

The .NET P/Invoke API is designed to call unmanaged libraries. `LibraryImport` is available for source-generated imports; the exact choice can be made when the native API and target platforms are settled.

### C++ expression library

Refactor the reusable engine away from the console entry point. The C++ library should own parsing, ASTs, evaluation, differentiation, simplification, and formatting. The CLI can remain as a small development tool, but it should call the same library APIs as the web application.

Keep the AST internal to the library. Prefer an immutable expression after parsing so evaluation can safely read it concurrently. The existing `std::unique_ptr` ownership is suitable for a uniquely owned tree; it does not need to be exposed or replaced for C# integration.

### Native API boundary

Build a shared library and provide a narrow C-compatible interface using `extern "C"`. Export only plain C-compatible values, fixed-layout structs, byte buffers, and opaque handles. Do not expose C++ classes, STL containers, `std::string`, `Node`, exceptions, or smart-pointer types across the ABI.

An initial API should cover these operations:

```text
create expression from UTF-8 source -> opaque expression handle or parse error
destroy expression handle
format expression or derivative -> caller-provided UTF-8 buffer
create derivative(handle, variable) -> new handle or error
evaluate one or a batch of variable assignments -> values and per-sample status
```

Use explicit status codes and error text. Define buffer lengths and ownership rules, validate null pointers and sizes, and ensure no C++ exception escapes an exported function. Prefix exported names consistently and document the ABI version. The C# side owns the opaque handle lifetime; the C++ library owns the AST and all internal allocations.

For graphing, a batch evaluation operation should accept multiple assignments (or an `x` sample array plus fixed values for other variables) and fill a caller-owned output array. Domain-invalid samples should be represented explicitly so the UI can leave gaps in the curve rather than silently drawing misleading values.

The initial implementation is deliberately smaller: `math_engine_differentiate` accepts UTF-8 expression bytes and a variable, then writes either derivative text or an error message into a caller-owned buffer. A zero-capacity call reports the required buffer size. The C# adapter retries with that size. The API returns a status code and never transfers AST ownership to .NET.

### Plotting and formula display

Use Plotly.js for the first interactive Cartesian plot. Its declarative traces and `Plotly.newPlot` / `Plotly.react` APIs provide graph rendering and updates without requiring the project to implement axes, pan, zoom, and hover from scratch. Keep plotting behind a small JavaScript interop module so the rest of the app does not depend on Plotly-specific data structures.

Bundle and pin the Plotly.js version with the application for repeatable builds. Add MathJax only when formatted mathematical notation is needed; plain expression text is enough for the earliest end-to-end MVP.

## Mathematical model and scope

The project notes currently mix two different problems:

1. An equation `F(x,y,z) = 0` defines a constraint surface. By itself, it does not define what should be maximized or minimized.
2. A constrained optimization problem has an objective and one or more constraints, for example `minimize f(x,y,z)` subject to `g(x,y,z) = 0`.

Represent these as distinct concepts in future analysis APIs:

```text
OptimizationProblem
  objective: expression
  variables: ordered variable list
  constraints: zero or more expressions
  analysis options: tolerances, initial guesses, search domain
```

For “extrema of a coordinate on `F = 0`,” the selected coordinate is the objective and `F = 0` is the constraint. This is different from unconstrained extrema and must be documented as such. For an objective plus equality constraints, a Lagrange-multiplier formulation is one possible method, but a solver still needs explicit convergence, feasibility, singularity, and classification behavior.

Do not promise to find every solution for arbitrary nonlinear expressions. Later numerical algorithms should report their search strategy, tolerances, residuals, convergence status, and cases that are degenerate or inconclusive.

## Python and future numerical libraries

Python is compatible with C++ smart-pointer-based classes through binding tools such as pybind11, which supports smart-pointer holders. That creates a Python binding; it does not directly connect the C++ AST to the C# Blazor app. Python and the C++ engine would still need an explicit boundary and deployment strategy.

For the MVP, do not add Python to the production runtime. It introduces another runtime, dependency set, and packaging path without solving the primary integration need. Python can still be useful as an independent experiment or test oracle. If a later feature benefits from SymPy or SciPy, decide whether Python owns that feature and define a stable input/output boundary rather than creating a second, partially compatible AST.

## Correctness, errors, and testing

Math correctness is a product feature. Before building analysis algorithms on the current engine:

- Define and test grammar precedence, associativity, valid numeric formats, and malformed input behavior.
- Return parse failures to callers instead of swallowing them in an expression constructor.
- Implement evaluation with explicit handling for division by zero, logarithm domains, invalid real powers, overflow, and non-finite results.
- Test each differentiation rule and combinations of rules.
- Test simplification without changing expression meaning, including boundary values and domain restrictions.
- Use finite-difference comparisons as an independent check for numeric derivatives where practical.
- Keep variable ordering consistent everywhere (initially `x`, `y`, `z`, and only include `u` if the product needs it).

There is already a concrete simplifier issue to address: it rejects `log(v)` when `v < 1`, although the natural logarithm is defined for all `v > 0`. Numeric parsing and error propagation also need focused tests before the engine is treated as reliable.

Use CTest with a small C++ test executable for parser, evaluator, derivative, simplifier, and native-API tests. Add .NET tests for C# request/result mapping and an integration test that loads the native library and exercises representative expressions. Keep known-answer tests for expressions and graph samples in version control.

## Build and deployment

The CMake project now builds the CLI tools, `MathEngineNative`, and its CTest target. The .NET project remains a separate build; its post-build target copies the native library and companion MinGW DLLs into the app output. Keep the native library and .NET process on the same OS and architecture. The next build-system improvement should be a repeatable CI job that builds both projects, runs CTest, and verifies the managed app can load the native library.

For local development, build the native target and tests first, then start the Blazor app:

```powershell
cmake -S .\CppEnvironment -B .\CppEnvironment\build -DBUILD_TESTING=ON
cmake --build .\CppEnvironment\build
ctest --test-dir .\CppEnvironment\build --output-on-failure
dotnet run --project .\CsEnvironment\Frontend\MathEngine.csproj
```

The frontend build copies the native library from `CppEnvironment/build/native` and fails clearly if it has not been built. Start with the current Windows development environment. Decide on Linux/macOS support before publishing cross-platform deployment artifacts; native library names, compiler runtimes, and packaging differ by platform. If the product later needs to run entirely in a browser without a server-side native library, evaluate WebAssembly separately rather than designing the MVP around it.

## Implementation sequence

1. **Stabilize the engine:** separate reusable library code from the CLI, define expression/error behavior, and add C++ tests.
2. **Add evaluation:** evaluate an expression for one variable assignment and then for batches of plot inputs.
3. **Expose the native boundary:** add the C ABI, error/status contracts, handle lifetime rules, and native API tests.
4. **Connect .NET:** add the P/Invoke adapter and test it loading the native library.
5. **Build the workbench:** replace the template home page with expression input, expression/result rows, and workspace state.
6. **Add graphing:** use Plotly.js and batched evaluation; handle invalid samples and update the graph on edits or range changes.
7. **Add analysis features later:** define the objective/constraint model first, then implement gradient/Jacobian, Hessian, numerical solving, and classification with explicit limitations.

## Key architectural decisions

| Decision | MVP choice |
| --- | --- |
| Frontend | Keep the existing .NET 10 Blazor Interactive Server app. |
| Authoritative expression engine | C++ library; keep the AST and smart-pointer ownership native. |
| C++/.NET integration | Shared library with a C ABI, called through P/Invoke. |
| Graphing | Plotly.js behind a small JavaScript interop wrapper. |
| Python | Do not embed for the MVP; consider only for a later, well-bounded feature. |
| Persistence | Keep workspace state in memory initially; add file/database persistence only when required. |
| Analysis scope | First deliver parse, evaluate, graph, and first derivative; defer general extrema solving. |
| Mathematical problem definition | Separate objective expressions from constraints. |