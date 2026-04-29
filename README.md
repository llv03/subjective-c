# Subjective C

Subjective C is a small compiler written in C. It compiles a Python-like surface syntax into C, then you compile the generated C.

## Features

- `class` with `extends` (single inheritance)
- Python-style `self` in methods
- `func` for functions and methods
- `var` (mutable) and `val` (immutable locals + immutable class fields)
- Curly-brace blocks (no indentation sensitivity)
- C `struct` passthrough
- Pointer interop via `c { ... }` raw C blocks inside functions
- Dynamic runtime values (`SV`) for untyped variables

## Build

```bash
make
```

This builds the standalone compiler binary named `subjectivec`.

## Install globally

```bash
make install
```

If permission is denied, run:

```bash
sudo make install
```

## Compile and run a Subjective C program

```bash
subjectivec compile examples/demo.sc examples/demo_gen.c
clang -std=c11 -O2 examples/demo_gen.c -lm -o demo_out
./demo_out
```

You can also let Subjective C choose the output C filename automatically:

```bash
subjectivec compile examples/demo.sc
```

And compile plus run in one command:

```bash
subjectivec run examples/demo.sc
```

Or run all demo steps:

```bash
make demo
```

## Language sketch

```txt
class Dog extends Animal {
    val species = "dog";
    var age = 1;

    func speak(self) {
        print("woof", self.species, self.age);
    }
}

func main() {
    var d = new Dog();
    d.speak();
    return 0;
}
```

## Notes

- This is a working prototype compiler with a custom runtime.
- Class fields are dynamic attributes.
- `val` is enforced for local variables at compile time and class fields at runtime.
- Raw C pointer code is supported through `c { ... }` blocks.
