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

## Proposed static typing (not implemented yet)

Typing context Gamma is a stack of variable-to-type maps. Constants infer Int or Bool; variables infer their nearest binding type. Arithmetic requires two Int operands and returns Int. Comparisons require two Int operands and return Bool. NEW requires Int and returns Ref Int. READ requires Ref Int and returns Int. LET infers initializer type before adding a new current-frame binding; WRITE requires Ref Int on left and Int on right. SKIP leaves Gamma unchanged. Sequences thread Gamma, blocks push/pop a frame. IF and WHILE require Bool conditions and check their bodies as blocks; outer Gamma remains unchanged. Parameters are distinct Int bindings and final expression must infer Int. No unification is needed for these monomorphic types.

## Feedback addressed

Use opaque runtime locations rather than the confusing phrase address literals. Explain environment and LET in main report. Remove mandatory annotations and direct binding assignment, add skip, use ML-style dereference and write syntax. Historical formative PDF still needs revision for final submission.
