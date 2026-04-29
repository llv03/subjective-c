struct Node {
    int value;
    struct Node *next;
};

class Animal {
    val species = "animal";
    var age = 0;

    func speak(self) {
        print("...", self.species);
    }
}

class Dog extends Animal {
    var name = "dog";

    func speak(self) {
        print("woof", self.name, self.age);
    }

    func birthday(self) {
        self.age = self.age + 1;
        return self.age;
    }
}

func add(a, b) {
    return a + b;
}

func pointer_demo() {
    c {
        int x = 41;
        int *p = &x;
        *p = *p + 1;
        printf("pointer value=%d\n", *p);
    }
    return 0;
}

func main() {
    var d = new Dog();
    d.speak();
    d.birthday();
    d.speak();

    var s = add(10, 32);
    print("sum", s);

    var heap = memalloc(64);
    print("heap ptr", heap);
    memfree(heap);

    pointer_demo();
    return 0;
}
