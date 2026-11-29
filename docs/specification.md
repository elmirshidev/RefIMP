# RefIMP v0.2 — specification and frontend design

## Abstract syntax

Types: Int, Bool, Ref Int. Expressions: integer, Boolean, variable, binary + - * <= ==, new(e), !e. Statements: skip, let x=e, e1:=e2, if e then B1 else B2, while e do B, block B. B is a sequence of statements. A program has distinct integer parameters, a statement sequence and a final integer expression. No direct reference literals appear in source syntax.

## Concrete syntax (EBNF)

```
Program    ::= "program" "(" [Parameters] ")" "{" {Statement} "return" Expr ";" "}"
Parameters ::= ID {"," ID}
Statement  ::= "let" ID "=" Expr ";" | Expr ":=" Expr ";" | "skip" ";"
             | "if" "(" Expr ")" Block "else" Block | "while" "(" Expr ")" Block | Block
Block      ::= "{" {Statement} "}"
Expr       ::= Comparison
Comparison ::= Additive [("<=" | "==") Additive]
Additive   ::= Product {("+" | "-") Product}
Product    ::= Unary {"*" Unary}
Unary      ::= "!" Unary | "-" Unary | Primary
Primary    ::= INTEGER | "true" | "false" | ID | "new" "(" Expr ")" | "(" Expr ")"
```

Unquoted braces mean repetition; brackets mean optional. Arithmetic repetitions fold left. Unary minus desugars to subtraction from zero. Comparisons are non-associative. Identifiers match `[a-zA-Z_][a-zA-Z0-9_]*`; integers match `[0-9]+`; whitespace and `//` comments are ignored. The lexer matches multi-character operators before single-character prefixes. Keywords are recognised after scanning whole identifiers. Integer lexemes are converted during parsing. Positive literals must fit signed 64-bit integers; the magnitude 9223372036854775808 is accepted only directly after unary minus (including leading zeros), producing the minimum signed integer. Other unary minus expressions desugar to subtraction from zero.

## Big-step operational semantics

Values are integers, Booleans and opaque `ref(l)` handles. Environment rho is a stack of finite variable-to-value maps; lookup searches innermost first. Declaration adds a fresh name to the current frame (duplicates prohibited). Existing bindings cannot be changed. Heap H maps allocated locations to integers; allocation chooses the smallest unused natural location. There is no deallocation.

Expression judgement `(e,rho,H) => (v,H')`; statement judgement `(s,rho,H) =>s (rho',H')`. Rules below specify successful evaluation:

- INT/BOOL: constants return their values and unchanged H.
- VAR: return lookup(rho,x), unchanged H.
- BIN: evaluate left to integer a and H1, then right in H1 to integer b and H2; apply the integer operation or comparison and return H2.
- NEW: evaluate e to integer n and H1; choose fresh l; return ref(l), H1[l -> n].
- READ: evaluate e to ref(l) and H1; return H1(l), H1.
- LET: evaluate e to v and H1; return declare(rho,x,v), H1.
- WRITE: evaluate lhs to ref(l) and H1, then rhs to integer n and H2; return rho, H2[l -> n].
- SKIP: return rho,H unchanged.
- EMPTY: empty sequence returns rho,H unchanged.
- SEQ: execute first statement, pass resulting state to remaining sequence.
- BLOCK: push empty frame, execute sequence, pop innermost frame; retain resulting heap.
- IF-T/IF-F: evaluate condition to Boolean and H1, execute selected block with rho,H1.
- WHILE-F: evaluate condition to false and H1; return rho,H1.
- WHILE-T: evaluate condition to true and H1, execute body, then execute loop recursively with resulting state.
- PROGRAM: initialise one frame with distinct input names bound to natural-number arguments, empty heap, execute body sequence, then evaluate final expression to an integer. Return that integer.

Mathematical arithmetic is over integers; the prototype restricts integers to signed 64-bit values with explicit overflow errors. Nontermination has no finite big-step derivation.

## Static typing (implemented in `src/typechecker.hpp`)

Every program is type checked after parsing and before execution. The checker uses only types: it never evaluates expressions, allocates cells or runs loops, so it also checks untaken branches and loop bodies that never execute.

Typing context Gamma is a stack of frames mapping names to types (Int, Bool, Ref Int). It has the same shape as the runtime environment rho but holds types, not values, and is a separate data structure. lookup(Gamma,x) finds the innermost binding; declare(Gamma,x,T) adds x to the top frame and requires x not already in that frame; push/pop add and remove a frame.

Judgements: `Gamma |- e : T` (expression e has type T), `Gamma |- s => Gamma'` (statement s is well typed and produces context Gamma'), `Gamma |- S =>* Gamma'` for sequences, and `|- P ok` for programs.

```
T-INT    Gamma |- n : Int                T-BOOL   Gamma |- true : Bool, Gamma |- false : Bool
T-VAR    lookup(Gamma,x) = T  ==>  Gamma |- x : T
T-ARITH  Gamma |- e1 : Int,  Gamma |- e2 : Int  ==>  Gamma |- e1 op e2 : Int    (op in + - *)
T-CMP    Gamma |- e1 : Int,  Gamma |- e2 : Int  ==>  Gamma |- e1 op e2 : Bool   (op in <= ==)
T-NEW    Gamma |- e : Int      ==>  Gamma |- new(e) : Ref Int
T-READ   Gamma |- e : Ref Int  ==>  Gamma |- !e : Int

T-LET    Gamma |- e : T,  x not in dom(top(Gamma))  ==>  Gamma |- let x = e  =>  declare(Gamma,x,T)
T-WRITE  Gamma |- e1 : Ref Int,  Gamma |- e2 : Int  ==>  Gamma |- e1 := e2  =>  Gamma
T-SKIP   Gamma |- skip  =>  Gamma
T-EMPTY  Gamma |- []  =>*  Gamma
T-SEQ    Gamma |- s => Gamma1,  Gamma1 |- S =>* Gamma2  ==>  Gamma |- s::S  =>*  Gamma2
T-BLOCK  push(Gamma) |- S =>* Gamma1  ==>  Gamma |- {S}  =>  Gamma
T-IF     Gamma |- e : Bool,  Gamma |- B1 => Gamma1,  Gamma |- B2 => Gamma2  ==>  Gamma |- if e then B1 else B2  =>  Gamma
T-WHILE  Gamma |- e : Bool,  Gamma |- B => Gamma1  ==>  Gamma |- while e do B  =>  Gamma
T-PROG   x1..xm distinct,  Gamma0 = [{x1:Int,...,xm:Int}],  Gamma0 |- S =>* Gamma1,  Gamma1 |- e : Int
         ==>  |- program(x1,...,xm) { S; return e } ok
```

Notes:

- No annotations are needed. Each expression form has exactly one possible type, determined by its syntax and the types of its variables, so types are computed bottom-up. Parameters are always Int. There are no functions, so there are no unknown types and no unification (unlike Hindley-Milner inference in lectures).
- T-LET types the initializer in the old Gamma, so `let x = x + 1;` refers to an outer x and fails if there is none. Shadowing an outer name is allowed, even with a different type.
- `==` and `<=` take integers only: there is no Bool or reference equality.
- T-IF checks both branches and T-WHILE checks the body once, whatever the condition's runtime value. T-BLOCK discards the block's frame, so block-local names never escape. Statements other than `let` leave Gamma unchanged.
- Being well typed does not guarantee termination or the absence of 64-bit overflow; those remain possible at run time. Runtime type checks in `ast.hpp` remain as defensive guards.
- Diagnostics start with `type error:`. AST nodes have no source positions, so messages quote the offending expression (binary expressions fully parenthesised; `-e` shown as `(0 - e)`) rather than a line number.

## Feedback addressed

Use opaque runtime locations rather than the confusing phrase address literals. Explain environment and LET in main report. Remove mandatory annotations and direct binding assignment, add skip, use ML-style dereference and write syntax. Historical formative PDF still needs revision for final submission.
