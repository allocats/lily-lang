# Lily

*Lily is a simple procedural programming language, aiming to bring the joy I find in C into a more modern and more fun approach.*

```
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⣀⣤⣤⡤⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⣴⣿⣿⠛⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡴⣡⣿⡿⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡀⠔⠒⠒⠢⢄⠀⠀⠀⠀⠀⢀⠞⢠⡟⢸⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⠎⠀⠀⠀⣀⡀⠈⠄⠀⠀⠀⠀⡘⢠⡏⠁⢸⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠘⠀⠀⠀⠀⠛⠇⠊⠀⠀⠀⠀⡰⠃⢹⢰⠀⢸⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢰⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢰⠇⡀⡿⡈⠀⢸⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⢆⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⡃⢡⠃⠅⠀⡾⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⠢⣀⠀⠀⠀⠀⠀⠀⠀⢸⣱⢸⠀⠂⢠⡇⠀⠀⣴⡀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠁⠂⠄⡀⠀⠀⠀⠀⡇⢸⢰⠀⢸⠀⢀⢾⡿⣷⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡠⠒⠀⠀⠐⠚⠴⣄⠀⠀⢱⢮⠀⢠⠋⠀⡎⣎⢠⢹⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⠎⠀⠀⠀⠀⠀⠀⠀⠈⠑⢄⠈⣿⢠⡟⠀⠀⣿⠂⣌⡾⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⠀⠀⢮⡁⠈⢂⠀⠀⠀⠀⠀⠡⡈⣿⡇⠀⠀⡇⡔⢾⠃⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⢂⠀⠈⠀⢀⠄⠀⠀⡴⠂⠀⠒⢬⠘⣇⠀⠀⣹⠾⠋⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⠉⠉⠁⠀⠀⢸⠀⢠⠔⠢⡄⠙⢜⡄⠀⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠰⠀⠸⠄⠀⢰⠀⠀⢳⡀⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠑⢄⡀⣀⠌⠀⠀⠀⢡⠃⠀⠀⡴⠊⠑⢤⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢳⠀⢰⠀⠀⣤⠀⢆⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢆⠸⠀⠀⢰⡀⢸⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡤⢶⣿⣯⣝⠢⢄⡀⠀⠀⠀⠀⠀⠀⠈⡄⡄⠀⠀⠉⠉⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠋⢿⡘⡧⠀⠱⣄⠀⣠⣤⣴⡄⠀⠱⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠸⠈⡇⢕⠀⠂⠈⢦⣣⠘⢸⡙⢄⠀⣿⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢠⠀⠇⠀⠣⡀⡄⠀⢇⠀⢘⡁⠈⡆⢸⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⢀⣀⣀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣀⡈⡇⠀⢀⠰⣷⣷⠈⢸⡀⠀⡇⠀⢸⣸⣆⣀⡀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⢀⠄⠊⠀⠀⠀⠀⣱⡄⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣠⠞⠛⠁⠈⢙⠠⢀⠠⢈⢿⣡⢺⡆⢤⢣⢀⡿⠁⠀⠀⠙⢢⠀⠀⠀⠀⠀⠀
⠀⠀⠠⠂⠀⠀⠀⠀⠀⠀⠛⠃⣀⡀⠀⠀⣀⡀⠀⠀⠀⠀⠀⠀⡌⠁⠀⠈⠁⠒⠦⠤⢀⣉⡪⡐⢿⣆⢀⢞⣢⣿⣖⡪⠁⢀⣂⢂⢇⠀⠀⠀⠀⠀
⠀⠀⡆⠀⠀⠀⠀⠀⠀⢀⠔⠉⠀⠀⠀⢀⡠⠬⢕⣠⡀⠀⠀⠈⡆⠀⣀⠉⠉⠀⢄⠀⠌⣙⣻⣿⣾⣿⣾⣿⣿⣯⣥⣤⡤⠀⠀⠙⠳⡵⡄⠠⠀⠀
⠀⠀⡄⠀⠀⠀⠀⠀⡰⠁⠀⠀⠀⠀⡔⠁⠀⠀⠀⠀⠙⢦⡀⢸⢱⢮⡟⠁⠀⠉⠢⢄⡠⠄⢒⡛⢿⣿⣿⣿⣅⠖⠒⠤⣤⠊⠉⠑⠒⠳⣥⠀⢃⠀
⠀⠀⠇⠀⠀⠀⠀⠀⡇⠀⠀⠀⠀⢘⠀⠀⠀⢀⣀⡀⠀⠀⢱⡈⣿⡾⠀⠀⠀⠀⠀⠠⠁⠒⠘⢰⡏⣿⣿⠋⠟⢵⡌⠁⢈⠱⡀⠀⠀⠀⠈⠇⠈⠀
⠀⠀⠘⣄⠀⠀⠀⠀⡇⠀⠀⠀⠀⠈⣆⠀⠀⠘⠁⢱⠀⠀⠀⠃⠉⠁⠀⠀⠀⠀⠀⠀⡇⠀⡰⠋⡰⠋⠙⠐⣐⠈⠈⠚⠈⢡⠘⠀⠀⠀⠀⠀⠀⡀
⠀⠀⠀⠈⠢⡀⠀⠀⠘⠀⠀⠀⠀⠀⠈⠢⣀⣀⡠⠎⠀⠀⠀⠘⠀⠀⠀⠀⠀⠀⠀⢘⠀⠠⠁⡀⠀⣀⠤⠊⠑⢤⡀⠀⠀⠄⢳⡇⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠈⠒⢄⡀⠀⠀⠀⠀⠀⠀⠀⠀⠁⠀⠀⠀⠀⢠⠇⠀⠀⠀⠀⠀⢀⡴⠋⡄⡆⠈⡠⠊⠀⠀⠀⠀⠀⠙⢤⣰⣤⣿⡇⠀⠀⠀⠀⢰⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠉⠒⡤⠴⠶⠍⠉⣉⠁⠒⠂⢠⣤⣋⠀⠀⠀⡠⠚⠉⠀⠀⠀⣇⣷⡼⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⠙⣿⠇⠀⠀⠀⢀⠇⠀
⠀⠀⠀⠀⠀⠀⠀⠀⢀⠔⠁⠀⠀⣀⣀⣀⣤⣤⣴⣖⣉⣀⠀⠡⠶⠮⣀⠀⠀⠀⠀⠀⠹⡁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡸⠀⠀⠀⢠⠎⠀⠀
⠀⠀⠀⠀⠀⠀⠀⢠⣊⣤⣶⣾⣿⣿⠿⣷⣦⣬⣉⠉⠉⠀⠀⠀⠀⠀⠀⠉⠒⠤⣀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⠔⠁⠀⠀⠀
⠀⠀⠀⠀⠀⢀⡴⠛⠋⠁⠀⠀⠀⠉⠛⢵⡪⢟⢦⡉⠓⢤⡀⠀⠀⠀⠀⠀⠀⠀⠀⠈⠑⠂⠤⠄⣀⣀⡀⠀⠀⠀⣀⣀⡠⠤⠐⠋⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⡠⠋⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠑⢆⠙⠿⣦⣀⠈⠲⢄⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠉⠉⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⢀⡾⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⠳⣄⠙⢎⠓⠦⣄⠈⠀⠀⠀⠀⠀⠀⠀⠀⠀⡠⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⢠⡺⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⠳⢄⡣⡀⠀⠉⠓⠦⠤⠤⠤⠤⠐⠒⢁⡠⠂⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠆⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠙⢳⣦⣄⣀⣀⣀⢀⣀⣀⠤⠒⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠸⢸⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⠰⢆⡀⠀⠀⡇⠀⠉⠉⠉⠉⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⡅⠘⡇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⠆⠀⠀⠀⠀⠀⡄⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠆⠀⢡⠀⠀⠀⠀⠀⠀⠀⠀⠀⢰⣷⠀⠀⠀⠈⡆⠀⠀⠀⠀⢠⠇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⢠⠀⠀⠳⡀⠀⠀⠀⠀⠀⠀⠀⢸⠏⠀⠀⠀⠀⠈⠐⠤⠤⠔⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠈⠆⠀⠀⠈⠑⠠⢤⣀⣀⠤⠔⠋⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠘⢆⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠑⢄⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
```

## Types

Lily supports various types and provides the user with a few builtins. Lily has builtin types, pointers, structs, unions, enums, function types, slices and arrays as part of its type system.

Example

```
my_i32: i32; // builtin primitive
my_ptr: ^i32; // pointer
my_other_ptr: ^^^^^i32; // pointers can point to pointers
my_nominal: MyStruct; // variables using primitives, structs, unions and enums as their types are declared like this
my_fn: fn(i32, i32) -> ^i32; // function type
my_array: [120]i32; // array, the size expression can be any compile time expression (this includes function calls!)
my_slice: []i32 = my_array[0:120]; // slice 
```

#### Builtins

- `void` - Represents nothing and can only be used in function return types or as a generic pointer (`^void`)
- `bool` - Represents boolean values, and maps to an `i8` under the hood
- `char` - Represents an ASCII value, and is a byte under the hood

- `i8`  - 8 bit signed integer
- `i16` - 16 bit signed integer
- `i32` - 32 bit signed integer
- `i64` - 64 bit signed integer

- `u8`  - 8 bit unsigned integer
- `u16` - 16 bit unsigned integer
- `u32` - 32 bit unsigned integer
- `u64` - 64 bit unsigned integer

- `isize` - Signed integer the same as a pointer on the host machine
- `usize` - Unsigned integer the same as a pointer on the host machine

- `f32` - 32 bit floating point
- `f64` - 64 bit floating point

- `string` - A `pointer & length` struct string used to represent strings, strings are 16 bytes on x86-64 systems

## Literals

### String Literals

String literals are delimited by double quotes

Example

```
"This is a string!"
```

### Character Literals

Character literals are delimited by single quotes

Example

```
'c'
'a'
'\n'
'\0'
```

### Numbers

Numeric literals can be written with underscores, `_`, to help improve the readability of literals 

```
x :: 1_000_000;
```

Furthermore integer literals can be prefixed to use a different base, `0b` for binary, `0x` for hexadecimal and `0o` for octal bases.

Example

```
base_16 :: 0xffff_ffff;
base_10 :: 123_123;
base_8  :: 0o123_777;
base_2  :: 0b1010_0011;
```

Floating point literals are not prefixed or suffixed, as of the time of writing only base 10 can be used for floating points, and determined by the presence of `.`.

Example

```
floating_point :: 0.1234_5678;
```

## Variable Declarations

Declaring variables can be done in a few ways. Lily has basic type inference only at the declaration level meaning types can be omitted in a variable declaration if an intialiser is specified. As of the time of writing, shadowing is not allowed within lily.

```
a: i32;
a: i32 = 0;
a := 0;
```

Constants exist in lily, but they are **compile time** constants, meaning that their value must be known at compile time. Making a variable constant can be done in two ways, either through the *const* keyword or through the `:` operator. An intialiser must be present for a constant declaration, furthermore constants cannot be mutated or reassigned.

```
a : i32 : 0;
a : const i32 = 0;
a : const i32 : 0;
```

As types can be inferred in declarations a constant declaration can look like this

```
MAX :: 999;
```

Alignments can be also defined for variables inside the type expression

```
x: i32 #align 64;
```

The alignment value can be any compile time constant expression, meaning it can be computed at compile time!

```
x: i32 #align #execute get_cache_line_size(arch);
```

## Assignments

Assignment statements assign a new value to a location 

```
x := 123; // declare variable 'x' with the value 123
x = 234; // assign 234 to x
```

Lily also supports compound assignments, these perform the operation on the variable and assign it the new value.

`+=`, `-=`, `*=`, `/=`, `%=`, `^=`, `|=`, `&=`, `>>=`, `<<=`

## Defers

Defer statements are statements that are made to be run at scope exit. In lily, defers run before the block returns and execute in reverse order, an they are very useful for cleaning up memory.

Example:

```
main :: fn() {
    defer println("a");
    defer println("b");
    defer println("c");
}
```

Will output the following:

```
c 
b 
a
```

Blocks can also be deferred!

```
main :: fn() {
    defer {
        println("a");
        println("b");
        println("c");
    };
}
```

## Returns

A return statement returns a value back to the function caller. It is important to note that the returning expression must be of the same type as the function declaration. If a function's return type is void (void by default if it is omitted), then the return statement cannot return a value. Anything after a return statement is not executed, and the compiler will emit a warning to notify you that there exists dead code after a return statement.

Example:

```
foo :: fn() {
    return; // Correct as there is no return type
}

bar :: fn() {
    return 1; // Error! the function declaration has no return type
}

baz :: fn() -> i32 {
    return 1; // Correct
}
```

## If Statements

An if statement runs a block of code if its expression evaluates to **true**, and an optional `else` block can be taken if the expression evaluates to **false**.

Example:

```
value :: true;

if value {
    println("true!");
} else {
    println("false!")
}
```

This will output:

```true!```

If statements can be chained onto `else` blocks, for example:

```
x :: 20;

if x == 0 {
    println("zero!");
} else if x == 10 {
    println("ten!");
} else if x == 20 {
    println("twenty!")
} else {
    println("something else!");
}
```

This will print:

```twenty!```

## While Loops

A while loop is a block that will continue to execute while its conditional expression is **true**.

Example:

```
x := 0;

while x < 10 {
    println("Hi there!");

    x += 1;
}
```

This will println `Hi there!` 9 times.

## For Loops

For loops behave the same as `while` loops, but is broken down into three parts 
1. Variable Declaration - The iterator to be used in the loop 
2. Condition - The expression that determines whether a loop runs or not 
3. Variable Step - The iterator's incremental step for every iteration. 

As of the time of writing, these are all mandatory and must be present in the for loop declaration.  

Example:

```
for i := 0; i < 10; i += 1 {
    println("for looping");
}
```

Will print ```for looping``` 9 times

## Continue 

Continue can only be used inside of loops (`for`, and `while`), and jumps the loop to the next iteration.

Example:

```
for i := 0; i < 10; i += 1 {
    if i % 2 != 0 {
        continue;
    }

    println("%", i);
}
```

This will output:

```
0
2
4
6
8
```

## Break

Break can only be used inside of loops, and will execute the loop entirely when called.

Example:

```
for i := 0; i < 10; i += 1 {
    if i == 5 {
        break;
    }

    println("%", i);
}
```

This will output:

```
0
1
2
3
4
```

## Structs

Structs is a data type that groups other data types (fields) into a single structure, structs can be defined as follows. As of the time of writing, lily does not support opague/anonymous structs, meaning if you wish to define a struct inside a declaration it must be given a proper declaration.

```
MyStruct :: struct {
    x: i32;
    y: i32;
    z: i32;
}
```

A struct field cannot be of the struct itself, but it can be a pointer to the same type

```
MyStruct :: struct {
    x: MyStruct;  // Error! This is not allowed
    y: ^MyStruct; // Correct! This is allowed thanks to indirection
}
```

Lily has auto dereferencing, there is no need for `->` operators when accessing fields, simply use them as normal through the `.` operator.

```
// Define the struct 'Point'
Point :: struct {
    x: i32;
    y: i32;
}

main :: fn() {
    // Allocate the struct
    point: ^Point = alloc(size_of(Point));

    point.x = 6; // Auto dereferencing
    point.y = 9; // Auto dereferencing
}
```

#### Struct Attributes

Attributes can be assigned attributes, at the time of writing only two are available: `packed` and `align`.

- **Packed**

This attribute forces the compiler to make the struct as small as possible, removing any padding that may exist, sets its alignment to 1 and does **not** reorder fields, fields remain in the order as defined by the programmer. 

```
MyStruct :: struct #packed {
    x: i8;
    y: i32;
}
```

In this example the struct `MyStruct` would normally be sized 8 bytes on 64 bit machines, but with the `#packed` directive, it will be condensed to 5 bytes in memory.

- **Align**

This attribute makes the struct be aligned to a certain size, it uses this syntax: `#align N` where `N` is an expression, it can be **any** expression as long as it is a compile time constant. 

```
MyStruct :: struct #align 16 {
    x: i32;
    y: i32;
}
```

Since `N` can be any expression it could be calculated at compile time!

```
alignment :: #execute calculate_alignment(); // Calculate alignment for certain architectures!

MyStruct :: struct #align alignment {
    x: i32;
    y: i32;
}
```
