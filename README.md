# METARESC: META data and RESource library for C language

[![YourActionName Actions Status](https://github.com/alexanderchuranov/Metaresc/workflows/ci/badge.svg)](https://github.com/alexanderchuranov/Metaresc/actions)

METARESC is a software library that implements reflection in the C
programming language. It lets you derive field metadata from
declarations of structures and unions. You may use a special METARESC
grammar for types declaration or get metadata from DWARF debug symbols
or \__builtin_dump_struct function available in Clang. The variables
of discovered types may be subsequently serialized into various
formats (XML, JSON, YAML, XDR) and deserialized later. To achieve this
the library adds metadata annotations to types. These annotations may
be used for many purposes far beyond just achieving persistence: deep
copy, recursive memory deallocation, automatic hashing and comparison
of structures, generic sorting.

<!-- markdown-toc start - Don't edit this section. Run M-x markdown-toc-refresh-toc -->
**Table of Contents**

- [METARESC: META data and RESource library for C language](#metaresc-meta-data-and-resource-library-for-c-language)
  - [How to build library:](#how-to-build-library)
    - [Ubuntu](#ubuntu)
    - [MacOs](#macos)
    - [FreeBSD](#freebsd)
    - [Windows](#windows)
  - [How to build a sample app](#how-to-build-a-sample-app)
  - [Serialization/deserialization interface](#serializationdeserialization-interface)
    - [Serialization](#serialization)
    - [Deserialization](#deserialization)
    - [Character encoding](#character-encoding)
    - [MR_PRINT helper macro](#mr_print-helper-macro)
  - [Types declaration macro language](#types-declaration-macro-language)
    - [Structure type declaration](#structure-type-declaration)
      - [Fields of a basic types](#fields-of-a-basic-types)
      - [Extended semantics for fields declaration](#extended-semantics-for-fields-declaration)
      - [Non-serializable fields](#non-serializable-fields)
      - [Fields renaming for serialization/deserialization](#fields-renaming-for-serializationdeserialization)
      - [Field declaration](#field-declaration)
      - [Pointer declaration](#pointer-declaration)
      - [Opaque data in XDR](#opaque-data-in-xdr)
      - [Function pointer declaration](#function-pointer-declaration)
      - [Bitfields declaration](#bitfields-declaration)
      - [Union declaration](#union-declaration)
      - [Array declaration](#array-declaration)
      - [Text metadata and resource information](#text-metadata-and-resource-information)
      - [NULL-terminated strings vs character arrays](#null-terminated-strings-vs-character-arrays)
      - [Pointers on character array types](#pointers-on-character-array-types)
      - [Intersecting pointers](#intersecting-pointers)
        - [How pointers are resolved at save](#how-pointers-are-resolved-at-save)
        - [Same pointer, different union branches](#same-pointer-different-union-branches)
        - [Validation of pointer sizes at load](#validation-of-pointer-sizes-at-load)
        - [Workaround: VOID size fields](#workaround-void-size-fields)
    - [Union type declaration](#union-type-declaration)
    - [Enumeration type declaration](#enumeration-type-declaration)
    - [Function pointer type declaration](#function-pointer-type-declaration)
    - [Metadata and resources definition for types](#metadata-and-resources-definition-for-types)
  - [Known limits](#known-limits)
    - [Types declaration](#types-declaration)
    - [Serialization graph](#serialization-graph)
    - [Parsed documents](#parsed-documents)
    - [Nesting depth](#nesting-depth)
  - [Build time and binary size](#build-time-and-binary-size)
    - [Measurements](#measurements)
    - [Overview](#overview)
    - [Recommendation](#recommendation)
  - [Extra features](#extra-features)
    - [Deep copy](#deep-copy)
    - [Recursive memory deallocation](#recursive-memory-deallocation)
    - [Objects hashing](#objects-hashing)
    - [Comparison of structures](#comparison-of-structures)
    - [Generic sorting](#generic-sorting)
    - [Structure of serialization graph](#structure-of-serialization-graph)
    - [Access and structure of type descriptor](#access-and-structure-of-type-descriptor)
    - [Access and structure of field descriptor](#access-and-structure-of-field-descriptor)
    - [Enumerations metadata](#enumerations-metadata)
  - [Internals](#internals)
    - [Error handling](#error-handling)
    - [Memory allocation](#memory-allocation)
    - [How to make certain field in type non-serializable](#how-to-make-certain-field-in-type-non-serializable)
    - [Formatted output to a resizable array](#formatted-output-to-a-resizable-array)
    - [Indexing framework](#indexing-framework)

<!-- markdown-toc end -->

## How to build library:

Install external dependencies `autoconf`, `automake`, `libtool`,
`pkg-config`, `flex`, `bison`, `libxml2-dev`, `libyaml-dev`,
`libtirpc-dev`, `check`. Clone Metaresc from GitHub, configure and
build according to the standard autoconf/automake process.

### Ubuntu

On Ubuntu, run the following command:

```console
# apt-get install git autoconf automake libtool pkg-config flex bison libxml2-dev libyaml-dev libtirpc-dev check
```

Check out Metaresc from GitHub

```console
$ git clone https://github.com/alexanderchuranov/Metaresc.git
$ cd Metaresc
$ git submodule update --init --recursive --remote
```

Run autoconf/automake generators:

```console
$ ./autogen.sh
```

Configure project for target system

```console
$ ./configure CFLAGS=-I/usr/include/tirpc LIBS=-ltirpc
```

Build and check library

```console
$ make -j 4 check
```
### MacOs

On MacOs install developer tools first:

```console
$ xcode-select --install
```

Install external dependencies:
```console
# brew install autoconf automake libtool pkg-config flex bison libxml2 libyaml check
```

Checkout and build Metaresc:

```console
$ git clone https://github.com/alexanderchuranov/Metaresc.git
$ cd Metaresc
$ git submodule update --init --recursive --remote
$ ./autogen.sh
$ ./configure HAVE_BISON=yes YACC=$(brew --prefix)/opt/bison/bin/bison
$ make -j 4 check
```

### FreeBSD

On FreeBSD 12.1 install external dependencies:
```console
# pkg install git autoconf automake libtool pkgconf flex bison libxml2 libyaml check
```

Checkout and build Metaresc:

```console
$ git clone https://github.com/alexanderchuranov/Metaresc.git
$ cd Metaresc
$ git submodule update --init --recursive --remote
$ ./autogen.sh
$ ./configure CFLAGS=-I/usr/local/include/
$ make -j 4 check
```

### Windows

Download and install msys2 from https://www.msys2.org/ and run the
following commands in the "MSYS2 UCRT64" shell.

Install external dependencies:

```console
# pacman --noconfirm -S --needed --overwrite "*" base-devel git autoconf automake libtool pkg-config flex bison mingw-w64-ucrt-x86_64-libyaml mingw-w64-ucrt-x86_64-check mingw-w64-ucrt-x86_64-toolchain
```

Checkout and build Metaresc:

```console
$ git clone https://github.com/alexanderchuranov/Metaresc.git
$ cd Metaresc
$ git submodule update --init --recursive --remote
$ ./autogen.sh
$ ./configure --without-libxml2 --disable-static --enable-shared
$ sed -i.bak -e "s/\(allow_undefined=\)yes/\1no/" libtool
$ make -j 4 check
```

## How to build a sample app

The instructions below cover the scenario where Metaresc is built
locally and is not installed into the system.

Create a folder at the same level as Metaresc. Start with hello world
stub that will use `metaresc.h`.

```c
#include <metaresc.h>
  
int main (int argc, char * argv[])
{
  MR_PRINT ("Hello world!\n");
  return (EXIT_SUCCESS);
}
```

The compiler must be told where to find the Metaresc header file, so
we add `-I../Metaresc/src` as a compilation flag. A minimal
`Makefile` for this app should be as follows: 

```make
all: sample

CFLAGS += -I../Metaresc/src `xml2-config --cflags` -lyaml
```

On Ubuntu (see [Ubuntu](#ubuntu)) all `Makefile` samples below also
need `-I/usr/include/tirpc` in `CFLAGS` and `-ltirpc` at the end of
`LDLIBS`, because the XDR headers and library come from libtirpc.

As a next step we will add some custom structure type definition,
variable of that type and serialization of this variable into format
consumable by C compiler as a static initialization of that type
(CINIT). For demonstration purposes sample app will define type for
the binary tree node with `char * value`.

Metaresc provides two basic layers that enables reflection in C. First
is a macro language that replaces standard type definition
semantics. Second is an API to introspect meta-data generated by macro
language and serialize structures according to this metadata. Macro
language is pretty similar to standard semantics of types definition
in C, but still requires some learning curve. In the following example
it should be self-explanatory.

```c
#include <metaresc.h>

TYPEDEF_STRUCT (tree_node_t,
		(char *, value),
		(tree_node_t *, left),
		(tree_node_t *, right),
		);
  
int main (int argc, char * argv[])
{
  tree_node_t root = {
    "root",
    (tree_node_t[]){ { "left" } },
    (tree_node_t[]){ { "right" } },
  };
  
  MR_PRINT ("tree = ", (tree_node_t, &root));
  return (EXIT_SUCCESS);
}
```

At this point we need to link our application against the statically built
Metaresc library files. `Makefile` should be extended as follows:
```make
all: sample

CFLAGS += -I../Metaresc/src `xml2-config --cflags`
LDLIBS += ../Metaresc/src/.libs/libmetaresc.a `xml2-config --libs` -lyaml
```

Output of this sample application is as follows:
```c
tree = {
  .value = "root",
  .left = (tree_node_t[]){
    {
      .value = "left",
      .left = NULL,
      .right = NULL
    }
  },
  .right = (tree_node_t[]){
    {
      .value = "right",
      .left = NULL,
      .right = NULL
    }
  }
}
```

You may find custom macro language for types definition as an
overkill. In this case you could use Metaresc macro language only for
metadata generation and keep definitions of your types in a plain
C. It basically means that you need to duplicate the type definition:
once in standard C and one more time with the Metaresc macro
language. In this case the global preprocessor variable `MR_MODE` should
be defined as `DESC`. The example above will look as follows:

```c
#include <metaresc.h>

typedef struct tree_node_t {
  char * value;
  struct tree_node_t * left;
  struct tree_node_t * right;
} tree_node_t;

#define MR_MODE DESC
TYPEDEF_STRUCT (tree_node_t,
		(char *, value),
		(tree_node_t *, left),
		(tree_node_t *, right),
		);
  
int main (int argc, char * argv[])
{
  tree_node_t root = {
    "root",
    (tree_node_t[]){ { "left" } },
    (tree_node_t[]){ { "right" } },
  };
  
  MR_PRINT ("tree = ", (tree_node_t, &root));
  return (EXIT_SUCCESS);
}
```

The metadata-generation macro validates at compile time that the provided
types match the types of the structure fields, but it is still on the user
to synchronize the list of fields with the original declaration. The order
of the fields could be arbitrary and the library will reorder them based
on offset for use in serialization. Necessity to keep types of fields
in sync might be annoying and overwhelming. The good news is that you
could omit the type specification in the macro language for all fields of
basic types (boolean, integer, float, complex, single characters,
strings, pointers on all types listed above and even pointers on
structures of base type). So example above could be reduced to:
```c
#include <metaresc.h>

typedef struct tree_node_t {
  char * value;
  struct tree_node_t * left;
  struct tree_node_t * right;
} tree_node_t;

#define MR_MODE DESC
TYPEDEF_STRUCT (tree_node_t, value, left, right);
  
int main (int argc, char * argv[])
{
  tree_node_t root = {
    "root",
    (tree_node_t[]){ { "left" } },
    (tree_node_t[]){ { "right" } },
  };
  
  MR_PRINT ("tree = ", (tree_node_t, &root));
  return (EXIT_SUCCESS);
}
```

For users of Clang 15+, the library provides one more option to
discover type descriptors. Use macro `MR_ADD_TYPES` for structs and
unions. This macro accepts variable number of type names. It will
automatically discover fields of most basic types, inline structures
and unions, bitfields, arrays and pointers of known types. Fields of
the following types are not supported: inline strings, enums, function
pointers. Example above will look as follows: 

```c
#include <metaresc.h>

typedef struct tree_node_t {
  char * value;
  struct tree_node_t * left;
  struct tree_node_t * right;
} tree_node_t;

MR_ADD_TYPES (tree_node_t);
  
int main (int argc, char * argv[])
{
  tree_node_t root = {
    "root",
    (tree_node_t[]){ { "left" } },
    (tree_node_t[]){ { "right" } },
  };
  
  MR_PRINT ("tree = ", (tree_node_t, &root));
  return (EXIT_SUCCESS);
}
```

I would expect that some of the users still will find this a bit
challenging and overcomplicated. For those users library provides a
way to generate metadata from compiler debug symbols. It adds some
complexity to a build process, but doesn't require any interaction
with a macro language. In this case sample above will look as follows:

```c
#include <metaresc.h>

typedef struct tree_node_t {
  char * value;
  struct tree_node_t * left;
  struct tree_node_t * right;
} tree_node_t;

int main (int argc, char * argv[])
{
  tree_node_t root = {
    "root",
    (tree_node_t[]){ { "left" } },
    (tree_node_t[]){ { "right" } },
  };
  
  MR_PRINT ("tree = ", root, "\n");
  return (EXIT_SUCCESS);
}
```
NB! With DWARF type discovery you also get type detection for the
  variables, so there is no need to specify types for serialization.
You need to add one more file to the project `sample_types.c`:

```c
#include <metaresc.h>

static mr_dwarf_t mr_dwarf =
#include "sample_types.h"
  ;

static inline void __attribute__((constructor)) mr_types_init (void) { mr_add_dwarf (&mr_dwarf); }
```

`Makefile` should be modified as follows:

```make
all: sample

sample: sample.o sample_types.o
sample_no_types: sample.o
	$(LINK.c) $^ $(LOADLIBES) $(LDLIBS) -o $@
sample_types.o: sample_types.c sample_types.h
sample_types.h: sample_no_types
	type dsymutil && dsymutil $? || echo "dsymutil not found"
	../Metaresc/src/mr_dwarf $? > $@

clean:
	$(RM) *.o sample_types.h

CFLAGS += -I../Metaresc/src `xml2-config --cflags` -O2 -g -Wall
LDLIBS += ../Metaresc/src/.libs/libmetaresc.a `xml2-config --libs` -lyaml
```
Here we build two binary executables: `sample` and
`sample_no_types`. Both executables link the `sample.o` object file, but
the real `sample` also requires `sample_types.o`. `sample_types.o` is
built out of `sample_types.c` mentioned above. This is a static
function that will be automatically executed at the start of
application (`__attribute__ ((constructor))`). This function adds to
library registry type descriptors that were discovered from DWARF debug
symbols. Those type descriptors come from the `sample_types.h`
file. The content of `sample_types.h` is generated in the build process with
the use of `mr_dwarf` utility. This utility takes an arbitrary list of
object files (on Linux only) and executables and dumps all types of
information found in debug symbols. This type information is presented
in a form of statically initialized structures of type `mr_td_t` known
as type descriptor of Metaresc. Makefile dependencies are made in a
way that first `sample.c` is compiled into object file `sample.o`,
this file is linked into `sample_no_types` executable, this executable
is processed with `dsymutil` (MacOS utility to extract debug symbols
in a separate folder consumable by libdwarf), afterwards `mr_dwarf` is
used to produce `sample_types.h` out of debug symbols, at this point
all dependencies for building `sample_types.o` are satisfied and
`sample_types.c` gets compiled, finally we do linking of `sample.o`
and `sample_types.o` into `sample` executable.

The output of this sample application is as follows:
```c
tree = {
  {
    .value = "root",
    .left = (tree_node_t[]){
      {
        .value = "left",
        .left = NULL,
        .right = NULL
      }
    },
    .right = (tree_node_t[]){
      {
        .value = "right",
        .left = NULL,
        .right = NULL
      }
    }
  }
}
```

Note the additional pair of braces compared to the output of the
previous samples. When a structure is passed to `MR_PRINT` without an
explicit type, it is serialized by its address, which adds one more
level of braces. Use `(tree_node_t, &root)` to get the output without
them.

## Serialization/deserialization interface
Library provides serialization/deserialization to/from following formats:
* CINIT - format consumable by C compiler for static initialization of
corresponding types
* JSON - [JavaScript Object Notation](https://www.json.org/json-en.html)
* YAML - [YAML Ain't Markup Language](https://yaml.org/)
* XML1 - builtin parser/serializer of XML
* XML2 - interface to libxml2
* SCM - Lisp-like notation
* XDR - binary format for [External Data Representation
Standard](https://tools.ietf.org/html/rfc4506)

Availability of each particular format is determined at the ./configure
stage of the build process.
* XML2 requires the libxml2 library
* YAML requires the libyaml library
* XDR is available as part of libc on most platforms, but in 2023 this
code was extracted into Sun's Transport-Independent RPC library for
Linux (libtirpc) in Debian-based distributions.
* Deserialization from CINIT/JSON/XML1/SCM requires bison/flex

### Serialization

`MR_SAVE_*` macros perform serialization.
`MR_SAVE_CINIT`/`MR_SAVE_JSON`/`MR_SAVE_YAML`/`MR_SAVE_XML1`/`MR_SAVE_XML2`/`MR_SAVE_SCM`
are string based serialization and require only two arguments: type of
the pointer and pointer on data. Type of the pointer by default should
be specified as a C language token. The save macro verifies that the
data pointer matches the specified type and then converts the type to a
string. The rest of the serialization process requires the type only as a
string. It might happen that user serialization function gets data
pointer as `void*` and type as a string. In this case you need to skip
type verification step and access serialization with stringified
type. Unfortunately library can't automatically detect in which form
type is provided, so you need to make some macro tricks for switching
between those two modes. All serialization macros internally use the
macro `MR_SAVE (type, pointer)`. This macro serializes data into
graph-like internal representation, which later on gets converted to
specific formats. By default `MR_SAVE` is defined to `MR_SAVE_TYPED`
which expects `type` to be a C token. There is another underlying
macro `MR_SAVE_STR_TYPED` which takes `type` as a string. User could
redefine `MR_SAVE` to `MR_SAVE_STR_TYPED` as needed.
There is also an option to pass a single argument for
`MR_SAVE_TYPED`. This is an equivalent of an empty `type` and single
passed parameter is used as a second parameter `pointer`. With
Clang library will detect type of the `pointer` and will convert it
to a string. On GCC this feature is not supported and empty `type` will
work only for pointers on basic types (`int`, `float`, `complex`,
`bool`, `char*`, etc) which doesn't really make much sense in real life
use cases. Semantics of empty `type` and single argument macro applies
to whole family of macros for all serialization formats.

Data pointer might be a pointer on a local array. In this case the
library will serialize the whole array. Example below demonstrates
serialization of an array with auto detection of pointer type (works
both with GCC and Clang).
```c
  int array[] = {1, 2, 3};
  char * dump = MR_SAVE_CINIT (array);
  /*
    might be MR_SAVE_CINIT ( , array);
    or MR_SAVE_CINIT (int, array);
  */
  if (dump)
    {
      MR_PRINT ("array = ", dump);
      MR_FREE (dump);
    }
```
This will output:
```c
array = {
  1,
  2,
  3
}
```

In case of failure, the serialization macro will return `NULL`. More
details on error handling could be found in section [Error
handling](#error-handling).
Memory allocated by serialization macros must be deallocated by
`MR_FREE` function. More details on memory allocation could be found
in section [Memory allocation](#memory_allocation)

`MR_SAVE_XDR (type, pointer, xdrs)` is a little bit different from the
rest. It requires 3 parameters. First two parameters are passed
directly to `MR_SAVE` as described above. The third parameter is an
XDR stream descriptor. This macro returns status of the operation as
an enum of type `mr_status_t`. Possible values of this enum are
`MR_SUCCESS` and `MR_FAILURE`.
Stream descriptor is a structure of type `XDR` that must be
initialized with a designated constructor. LibC/libtirpc provides constructor
(`xdr_create`) for stream that will redirect serialized data to file
descriptor. Metaresc also provide constructor (`mr_xdrra_create`) that
will store serialized data into memory. 
For convenience purposes library also provides wrapper macro
(`MR_SAVE_XDR_RA (type, pointer)`) that has all the boilerplate
code for serialization into memory and returns the result in the form of
a *resizable array* (`mr_rarray_t`). The declaration of the type can be found
in mr_protos.h. Other serialization methods also have corresponding
`MR_SAVE_*_RA` equivalents for serialization to *resizable array*.

For serialization to XML user could either use specific method
(XML2 for libxml2 and XML1 for custom serialization) or just use
`MR_SAVE_XML`/`MR_SAVE_XML_RA` that will redirect to a first available
option (XML2 by default). XML1 custom serialization implemented to
fully match output of `xmlDocDumpFormatMemory ()` from libxml2. The
benefit of XML1 vs XML2 is a 40% reduction of the memory footprint and
comparable improvement in performance.

### Deserialization
The `MR_LOAD_*` macro family performs deserialization. There are two options
for how those macros could be used:
* with 3 arguments `(type, src, dst)` those macro will return status
  of the operation. In this case `type` is a C language token that
  define type of loading structure, `src` is either a string in
  designated format or an XDR stream handler, `dst` is a pointer of
  `type*` where data should be loaded. With Clang first parameter
  could be empty because `type` could be derived from the `dst` pointer.

* the same macro with 2 arguments `(type, src)` will return a
  structure of designated type. Error handling in this case could be
  intercepted via logging callback described in [Error
  handling](#error-handling) section.

Example below demonstrates the concept:
```c
#include <metaresc.h>

TYPEDEF_STRUCT (mr_div_t,
                int quot,
                int rem,
                );

int main ()
{
  mr_div_t div3, div2 = MR_LOAD_CINIT (mr_div_t, "{1, 2}");
  mr_status_t status = MR_LOAD_CINIT (mr_div_t, "{3, 4}", &div3);
  MR_PRINT ("div2 = ", (mr_div_t, &div2, JSON),
	    "status = ", (mr_status_t, &status),
	    "div3 = ", (mr_div_t, &div3, JSON)
	    );
  return (EXIT_SUCCESS);
}
```
The output of this program is:
```c
div2 = {
  "quot": 1,
  "rem": 2
}
status = MR_SUCCESS
div3 = {
  "quot": 3,
  "rem": 4
}
```

For unification purposes all formats also support loading from
*resizable arrays*. Macros
`MR_LOAD_*_RA (type, resizable_array, dst)` takes a pointer on a
`resizable_array_t` as a second argument. Those macros also could
be used with 2 arguments, assuming the same semantics as the primary versions
of the load macros.

Note that Metaresc serialization/deserialization supports cross
referencing of pointers on the same object. Object will be serialized
only once and other references on this object will be annotated
accordingly, so deserialization process will be able to restore
pointers correctly. This also imposes a limitation on deserialization
with simplified semantics (2 arguments). It should not be used if the
serialization tree may contain a pointer to a root object. The
simplest example of this case is a linked list element referring to
its root element.

```c
#include <metaresc.h>

TYPEDEF_STRUCT (linked_list_t,
		(linked_list_t *, next),
		);

int main ()
{
  linked_list_t linked_list;
  linked_list.next = &linked_list;
  char * dump = MR_SAVE_YAML (linked_list_t, &linked_list);
  if (dump)
    {
      linked_list_t ll3, ll2 = MR_LOAD_YAML (linked_list_t, dump);
      mr_status_t status = MR_LOAD_YAML (linked_list_t, dump, &ll3);
      bool ll2_self_referenced = &ll2 == ll2.next;
      bool ll3_self_referenced = &ll3 == ll3.next;
      MR_PRINT ("YAML:\n\n", dump, "\n\n",
		"status = ", (mr_status_t, &status),
		"ll2_self_referenced = ", ll2_self_referenced, "\n",
		"ll3_self_referenced = ", ll3_self_referenced, "\n");
      MR_FREE (dump);
    }
  return (EXIT_SUCCESS);
}
```
The output with Clang 18 is:
```c
YAML:

--- &ref_idx_1
next: *ref_idx_1
...


status = MR_SUCCESS
ll2_self_referenced = false
ll3_self_referenced = true
```

The value of `ll2_self_referenced` is compiler dependent. The
simplified (2 arguments) form returns the structure by value, so the
restored `next` pointer refers to `ll2` only if the compiler does not
copy the returned object. GCC 13 prints
`ll2_self_referenced = true` for the same program. Use the 3
arguments form if the result must be restored in place.

### Character encoding
Strings and character arrays are stored as bytes, and Metaresc treats
them as UTF-8 in the formats whose documents are text in Unicode:
* JSON and XML1 write valid UTF-8 sequences as they are. A byte that is
  not a part of a valid sequence is escaped as a code point of the same
  value (`\u00ff` in JSON, `&#xFF;` in XML).
* XML2 lets libxml2 write characters beyond ASCII as character
  references (`&#xE9;`).
* YAML lets libyaml escape characters beyond ASCII (`"caf\xE9"`). A
  byte that is not a part of a valid sequence is saved as a code point
  of the same value, as in JSON (`"\xFF"`).
* CINIT and SCM escape every byte beyond ASCII separately (`\303\251`
  in CINIT, `\xc3;\xa9;` in SCM), so they keep any bytes.
* XDR writes the bytes as they are.

On load, JSON decodes `\uXXXX` escapes, including surrogate pairs, and
XML decodes `&#xXXXX;` and `&#NNNN;` references into UTF-8. A lone
surrogate or a code point beyond U+10FFFF is loaded as U+FFFD (the
replacement character).

A single `char` holds one byte. JSON and XML save a `char` above 127
as a code point of the same value (`"\u00e9"` in JSON), and a code
point from U+0080 to U+00FF loads back into the same byte. The other
formats save the byte itself (`0xe9` in YAML, `'\351'` in CINIT).

Two cases do not load back into the same bytes in JSON, XML and YAML:
* A character array that is cut in the middle of a multi-byte sequence
  ends with bytes that are not valid UTF-8. They are escaped as code
  points and load as UTF-8 sequences of those code points.
* Documents that were saved before UTF-8 support escaped every byte
  beyond ASCII separately: `café` was saved as `"caf\u00c3\u00a9"`.
  Such a document now loads as `cafÃ©`.

### MR_PRINT helper macro
For logging and debugging purposes it's useful to have a wrapper layer
that will incorporate standard routine for output of serialized objects:
serialization to string, `NULL` checking, output to file and memory
deallocation. Metaresc provides `MR_PRINT` and `MR_FPRINT` macros
that hides all the boiler plate code and simulate Python-like
semantics. Those variadic macros automatically detect the type of
arguments and output them with proper formatting.
Supported types are: strings, characters, booleans,
integers, float, complex, pointers. Pointers on basic types also
output content of referenced memory. With Clang pointers on structures
and unions are also augmented with serialized content of referenced
memory. Arguments in parentheses are passed to serialization
engine. There should be 2 or 3 arguments in parentheses
to trigger serialization routine. 2 arguments case is `(type,
pointer)` that are passed to serialization macro. Default
serialization method is CINIT, but you can change this preprocessor
variable MR_PRINT_SERIALIZATION_METHOD. 3 arguments case is `(type,
pointer, format)` that allows to serialize into any other supported
format. Possible formats are: CINIT, JSON, YAML, SCM, XML, XML1, XML2.

`MR_PRINT` output to `stdout` and `MR_FPRINT` use the first argument as
file descriptor. Both macros return the number of output bytes.

## Types declaration macro language

Metaresc provides 4 top level macro definitions.
* `TYPEDEF_STRUCT` - equivalent for `typedef struct type_t {} type_t;`
* `TYPEDEF_UNION` - equivalent for `typedef union type_t {} type_t;`
* `TYPEDEF_ENUM` - equivalent for `typedef enum type_t {} type_t;`
* `TYPEDEF_FUNC` - works for definition of function pointer types

### Structure type declaration
`TYPEDEF_STRUCT` must have at least one argument - struct type name.
All consequent arguments are delimited by comma and considered as a
structure fields declarations. Empty declarations are ignored. Fields
declarations could be presented in a multiple forms:
1. most of the basic types could be declared in a standard C notation
2. pointers, fields of a custom types, arrays, function pointers
should be declared as a structured set in parentheses
3. non-serializable fields, anonymous unions looks like a
macro calls, i.e. a `keyword (...)` followed by a set of
arguments in parentheses.

#### Fields of a basic types
This is a simplified notation for basic types. It allows declaration
of a **single** field with a type name that consists of the following
keywords:
* `unsigned`
* `signed`
* `char`
* `short`
* `int`
* `long`
* `bool`
* `float`
* `double`
* `complex`
* `int8_t`
* `uint8_t`
* `int16_t`
* `uint16_t`
* `int32_t`
* `uint32_t`
* `int64_t`
* `uint64_t`
* `__int128`
* `mr_int128_t`
* `mr_uint128_t`
* `size_t`
* `ssize_t`
* `long_double_t`
* `string_t`
* `mr_ptr_t`
* `volatile`
* `const`
* `_Atomic`
* `struct`
* `union`
* `enum`
* `__attribute__ (...)`

Here is a valid example:
```c
TYPEDEF_STRUCT (sample_t,
		int x,
		long int y,
		long long int z,
		volatile long long int v,
		_Atomic bool b,
		__attribute__ ((packed)) bool packed_bool,
		);
```

You can add your own keywords to the list. For that you need to define a macro
`MR_IS_BUILTIN_yourkeyword` to resolve into `yourkeyword,`. For example declaration
of fields of user defined types could be as follows:
```c
#define MR_IS_BUILTIN_sample_t sample_t,

TYPEDEF_STRUCT (extended_sample_t,
	        sample_t base,
	        string_t str,
		);
```

#### Extended semantics for fields declaration
Extended semantics allows not only declaration itself, but also a
metadata definition. User could augment fields with text metadata and
arbitrary structured resources. User could access metadata and
resources at runtime via reflection API provided by Metaresc. Field
declaration is presented as positional set of parameters in
parentheses:

(type, name, _suffix_, _text\_metadata_, _{ pointer\_on\_resources\_array }_, _resource\_type_, _resources\_array\_size_)

Only the first two parameters are mandatory, the rest are optional.
1. **type** is a field type. If you need to apply any `__attribute__
   (())` to the field those attributes should go first in the type
   name.
2. **name** is a field name
3. **_suffix_** is used for declaration of arrays, function pointers
   and bitfields
4. **_text\_metadata_** is a user defined string
5. **_pointer\_on\_resources\_array_** (**_resource_**) is a `void*`
   pointer that user can initialize with a pointer on array of
   structured resources
6. **_resource\_type_** is a string that defines type of resource pointer
7. **_resource\_array\_size_** is an integer value that denotes size
   of resource array in bytes 

**_text\_metadata_** and **_resource_** information are available at
  run-time through reflection API.

Example below demonstrates extended semantics:
```c
TYPEDEF_STRUCT (sample_t,
		(int, field),
		(__attribute__ ((aligned (16))) int, attributed_field),
		(int *, pointer),
		(int **, double_pointer),
		(int, array1d, [2]),
		(int, array2d, [2][2]),
		(int, array3d, [2][2][2]),
		(int, array4d, [2][2][2][2]),
		(int *, pointers_array, [2]),
		(int, function, (int)),
		(int, int_bitfield, : sizeof (int) * __CHAR_BIT__ - 1),
		(bool, bool_bitfield, : 1),
		(int, metadata, /* suffix */, "text metadata"),
		(int, void_resource, /* suffix */, /* text metadata */, { "string as a void pointer" }),
		(int, structured_resource, /* suffix */, /* text metadata */, { (sample_t[]){{0}} }, "sample_t"),
		(int, structured_resources_array, /* suffix */, /* text metadata */, { (sample_t[]){{0}, {1}} }, "sample_t", 2 * sizeof (sample_t)),
		);
```

#### Non-serializable fields
For the fields that should not be serialized use keyword `VOID` or `_`
as a keyword for declaration. Metaresc still detect type of those
fields, but skip them at the serialization/deserialization process.
Note that function pointers needs to be declared without braces and
asterisk, and asterisk for pointers should be a part of type, but not
a field name. You could also use those key words as a prefix for
fields with types declared as `MR_IS_BUILTIN_yourkeyword`.
Sample declaration as follows:

```c
TYPEDEF_STRUCT (non_serializable_t,
		VOID (int, field),
		VOID (int *, pointer),
		VOID (int, array, [2]),
		VOID (int, function, (int)),
		VOID (int, bitfield, : 4),
		_ (char *, metadata, /* suffix */, "alternative way to declare non-serializable fields"),
		_ int builtin_type_variable,
		_ __attribute__ ((aligned (16))) int attributed_variable,
		);
```

#### Fields renaming for serialization/deserialization
By default a field is serialized under its name in the C declaration.
This could be inconvenient if the data is exchanged with a system that
uses a different naming convention, e.g. camelCase in JSON while the C
code follows snake_case. A name used in serialized documents could be
overridden with a designated initializer of the field descriptor
`.name.str = "new_name"`. Put it right after the text metadata, i.e. as
the fifth parameter of the field declaration. Skipped optional
parameters are left empty:

```c
TYPEDEF_STRUCT (struct_t,
		(int, snake_style, , , .name.str = "camelStyle"),
		(int, other_field),
		);
```

Serialization of this type produces the new name, and all
deserializers accept it:

```json
{
  "camelStyle": 1,
  "other_field": 2
}
```

The default name is also set by the declaration macro, so the
override initializes the same member twice. Clang reports this with
the warning `initializer overrides prior initialization of this
subobject`. Add `-Wno-initializer-overrides` to the compiler flags to
suppress it. Metaresc's own build uses this flag, and it is required
for other declarations that rely on designated initializers as well.

Name of the field in the C structure stays the same
(`snake_style`). Only the name in the serialized document is changed,
and the original name is no longer recognized on loading.

#### Field declaration
Type of the field may consist of multiple tokens and could include
keywords: `const`, `volatile`, `_Atomic`, `restrict`, `struct`,
`union`, `enum`. Name of the field must be strictly one token.

#### Pointer declaration
Metaresc is capable to resolve pointers on basic types and on custom
user's types. `char *` is treated as pointer on a NULL-terminated
string, but not a pointer on a single character. Double pointers are
also supported.

Default serialization of a pointer is a single instance of designated
type, but Metaresc also supports representation of pointers as arrays
of variable size. Size of the array in this case should be provided as
another field of the first wrapping structure (i.e. resolution of
pointers within unions require the context of the first top-level structure
that contains this union). Size may be specified either in bytes and
serialization engine will calculate number of elements based on size
of base type of the pointer, or user may provide a field with a number
of elements in this variable size array. The difference between those
two methods is the same as for memory allocators in Libc. `malloc
(size_t size)` takes a single argument and it is up to the user to
manage objects within this range. On the other hand `calloc (size_t
count, size_t size)` takes two arguments and ensure that total
allocated range will fit `count` elements of `size`
bytes. `size`/`count` field could be specified via structured resource
of the pointer field. There are two options how this could be done.

1. User may specify name of the `size`/`count` field as a string and denote 
that type of the resource is a `"size_field_name"` or
`"count_field_name"`. Sample declaration as follows:

```c
TYPEDEF_STRUCT (resizable_array_t,
		(sample_t *, array, /* suffix */, /* text metadata */, { "array_size" }, "size_field_name"),
		ssize_t array_size,
		);

// The same example with counter of elements
TYPEDEF_STRUCT (resizable_array_t,
		(sample_t *, array, /* suffix */, /* text metadata */, { "array_count" }, "count_field_name"),
		ssize_t array_count,
		);
```
Existence of the `size`/`count` field could be validated only at the run-time,
so this method makes a loosely-coupled definition.

2. Another way to specify `size`/`count` field is to provide `offset` of this
field as a structured resource. Type of structured resource in that
case should be `"size_field_offset"` or `"count_field_offset"`.  Sample
declaration as follows:

```c
TYPEDEF_STRUCT (resizable_array_t,
		(sample_t *, array, /* suffix */, /* text metadata */, { .offset = offsetof (resizable_array_t, array_size) }, "size_field_offset"),
		ssize_t array_size,
		);

// The same example with counter of elements
TYPEDEF_STRUCT (resizable_array_t,
		(sample_t *, array, /* suffix */, /* text metadata */, { .offset = offsetof (resizable_array_t, array_count) }, "count_field_offset"),
		ssize_t array_count,
		);
```
This method ensures that `size`/`count` field is presented in
designated structure, but does not verify that `pointer` and
`size`/`count` fields are within the same structure and `size`/`count`
field has appropriate type. This validation happens at
run-time. `size`/`count` field might be of any integer type including
`bool` and `char`. It could also be an `enum` or `bitfield` which are
integer types by language design. `size`/`count` field could also be a
pointer on any type listed above except `bitfield`. `bitfields` could
be specified as `size`/`count` field only with the first declaration
method, because compiler can't calculate `offsetof` for the
`bitfields`. 

Please note that for serialization of double pointers size/count
specification will affect only top level pointer, and second level
pointer will be serialized as a single element.

You may also use naming convention for this kind of
declarations. Pointers without user defined resources will be
automatically augmented with `size`/`count` fields based on naming
convention. Fields named as a name of the pointer with suffix
`_size`/`_count` are considered as fields designated `size`/`count`
fields. If both fields are presented (`ptr_size`/`ptr_count`) then
`ptr_count` takes the precedence. This naming convention works for all
types registered in Metaresc including types derived from DWARF and
`MR_ADD_TYPES()`.

Example above could be shortned to:
```c
TYPEDEF_STRUCT (resizable_array_t,
		(sample_t *, array),
		ssize_t array_size,
		);

// The same example with counter of elements
TYPEDEF_STRUCT (resizable_array_t,
		(sample_t *, array),
		ssize_t array_count,
		);
```

For future backward compatibility purposes you may use macro
`MR_POINTER_SIZE_FIELD()` and `MR_POINTER_COUNT_FIELD()` to properly
form names with appropriate suffix. Example above will read as:
```c
TYPEDEF_STRUCT (resizable_array_t,
		(sample_t *, array),
		ssize_t MR_POINTER_SIZE_FIELD (array),
		);

// The same example with counter of elements
TYPEDEF_STRUCT (resizable_array_t,
		(sample_t *, array),
		ssize_t MR_POINTER_COUNT_FIELD (array),
		);
```

#### Opaque data in XDR
A `void *` field named `MR_OPAQUE_DATA` with a size field is a block of
raw bytes. XDR writes the block as it is, with the size from the size
field, and loads it back into a newly allocated block. The size field
holds the number of bytes and is declared with `"size_field_name"` or
`"size_field_offset"`. `void` has no elements, so a count field
(`"count_field_name"`, `"count_field_offset"`) of a `void *` is also
read as a number of bytes. The loader rejects a stream whose size
field does not match the block. Text formats (XML, JSON, YAML, CINIT,
SCM) do not know the content of a `void *` and save it as NULL. A
pointer of any other type named `MR_OPAQUE_DATA` is an ordinary pointer
in all formats.

```c
#include <stdio.h>
#include <string.h>
#include <metaresc.h>

TYPEDEF_STRUCT (blob_t,
                (char *, name),
                (void *, MR_OPAQUE_DATA, , "raw bytes of the blob", { "size" }, "size_field_name"),
                (uint32_t, size),
                );

int main (void)
{
  unsigned char bytes[] = { 0xde, 0xad, 0xbe, 0xef, 0x42 };
  blob_t blob = { .name = "sample", .MR_OPAQUE_DATA = bytes, .size = sizeof (bytes) };

  mr_rarray_t ra = MR_SAVE_XDR_RA (blob_t, &blob);
  MR_PRINT ("XDR stream: ", ra.MR_SIZE, " bytes\n");

  blob_t loaded;
  memset (&loaded, 0, sizeof (loaded));
  if (MR_SUCCESS == MR_LOAD_XDR_RA (blob_t, &ra, &loaded))
    MR_PRINT ("loaded ", loaded.size, " bytes, same content: ",
              memcmp (loaded.MR_OPAQUE_DATA, bytes, sizeof (bytes)) ? "no" : "yes", "\n");
  MR_FREE_RECURSIVELY (blob_t, &loaded);
  MR_FREE (loaded.MR_OPAQUE_DATA);
  MR_FREE (ra.data.ptr);

  MR_PRINT ("JSON: ", (blob_t, &blob, JSON));
  return (EXIT_SUCCESS);
}
```
Output:
```
XDR stream: 36 bytes
loaded 5 bytes, same content: yes
JSON: {
  "name": "sample",
  "mr_opaque_data": null,
  "size": 5
}
```
`MR_FREE_RECURSIVELY` does not free the block of a `void *`, so the
loaded block is freed separately.

A block of bytes pays off for types that are not aligned to 4 bytes,
like `uint8_t`. XDR pads every element of an array to 4 bytes, so an
array of 1000 `uint8_t` takes 4032 bytes of the stream, and the same
bytes as opaque data take 1040 bytes. To keep the typed array for the
other formats, declare an anonymous union of the typed pointer and
`void * MR_OPAQUE_DATA`, and discriminate it with a boolean flag:

```c
#include <stdio.h>
#include <string.h>
#include <metaresc.h>

TYPEDEF_STRUCT (blob_t,
                (bool, xdr_serialization, , "selects the branch of the union"),
                ANON_UNION (data),
                (uint8_t *, bytes, , "array of bytes for text formats", { "size" }, "size_field_name"),
                (void *, MR_OPAQUE_DATA, , "the same bytes as one block for XDR", { "size" }, "size_field_name"),
                END_ANON_UNION ("xdr_serialization"),
                (uint32_t, size),
                );

int main (void)
{
  uint8_t bytes[1000];
  memset (bytes, 0x42, sizeof (bytes));
  blob_t blob = { .bytes = bytes, .size = sizeof (bytes) };

  mr_rarray_t ra = MR_SAVE_XDR_RA (blob_t, &blob);
  MR_PRINT ("XDR stream of the array of bytes: ", ra.MR_SIZE, " bytes\n");
  MR_FREE (ra.data.ptr);

  blob.xdr_serialization = true;
  ra = MR_SAVE_XDR_RA (blob_t, &blob);
  MR_PRINT ("XDR stream of the opaque data: ", ra.MR_SIZE, " bytes\n");

  blob_t loaded;
  memset (&loaded, 0, sizeof (loaded));
  if (MR_SUCCESS == MR_LOAD_XDR_RA (blob_t, &ra, &loaded))
    MR_PRINT ("loaded ", loaded.size, " bytes, same content: ",
              memcmp (loaded.bytes, bytes, sizeof (bytes)) ? "no" : "yes", "\n");
  MR_FREE_RECURSIVELY (blob_t, &loaded);
  MR_FREE (loaded.MR_OPAQUE_DATA);
  MR_FREE (ra.data.ptr);

  blob.size = 3;
  blob.xdr_serialization = false;
  MR_PRINT ("JSON: ", (blob_t, &blob, JSON));
  return (EXIT_SUCCESS);
}
```
Output:
```
XDR stream of the array of bytes: 4032 bytes
XDR stream of the opaque data: 1040 bytes
loaded 1000 bytes, same content: yes
JSON: {
  "xdr_serialization": false,
  "data": {
    "bytes": [
      66,
      66,
      66
    ]
  },
  "size": 3
}
```
The flag is saved with the data, so the loaded object has the branch
that was saved. Set the flag before saving: `true` for XDR, `false`
for the other formats.

#### Function pointer declaration
If **_suffix_** is an expression in parentheses, then this field is
treated as a function pointer declaration. I.e. declaration is
equivalent of `type (*name) suffix;` as a standard type
declaration. List of function arguments is processed and Metaresc type
descriptor contains this list in a structured way. This information
could be retrieved at run-time through reflection API. User must not
use arguments names in this declaration. Variadic functions should be
declared as non-serializable fields. Metaresc serialize function
pointers as function names retrieved via `dladdr ()`. You need to
compile with `-rdynamic` flag to enable resolution of pointers into
function names at run time. If function name is not available then the
pointer is serialized as hex value of a pointer. To make a function
pointer field non-serializable add a prefix `VOID` or `_`.

```c
TYPEDEF_STRUCT (functions_t,
		(int, my_fork, ()),
		(int, my_fork_implicit_void, (void)),
		(int, my_vprintf, (const char * restrict /* format */, va_list /* ap */)),
		VOID (int, my_printf, (const char * restrict /* format */, ...)),
		_ (int, my_scanff, (const char * restrict /* format */, ...)),
		);
```

#### Bitfields declaration
Bitfields could be declared with the same semantics as arrays and
function pointers. If **_suffix_** is a semicolon and bitfield width
then Metaresc will automatically detect bitfield declaration. **type**
must be one of integer types including `bool`. `enums` are  also
represented as integer types by language design.

Sample declaration as follows:

```c
TYPEDEF_STRUCT (bitfields_t,
		(int, size, : sizeof (int) * __CHAR_BIT__ - 1),
		(bool, used, : 1));
```

#### Union declaration
Union field declaration works as declaration of any other type. The
tricky part is how to differentiate which branch of the union to
serialize at run-time. **_text\_metadata_** of the union field works
for identification of discriminator. Discriminator is a field in
serialization hierarchy that in run-time identifies active branch of
the union. The reason why this field might not be in parent structure
is because for structures like linked lists or trees it makes sense to
have this discriminator only at the top level, but not in individual
nodes. If **_text\_metadata_** is not specified the union is serialized as
a first branch in union declaration. The same default serialization
works in case if discriminator was not found at run-time. Identification
of the active branch is based on the type of the discriminator field:

* Integer types and booleans are interpreted as an index of active
  branch. 0-indexing is used.

* Dynamic (`char *`) and static (`char[]`) strings are interpreted as
  a name of the active branch.

* `enums` resolves to a name of active branch based on
  **_text\_metadata_** of `enum` value.

* Bitfields resolves based on their base type.

* Structures and unions resolves as a first field recursively down to
  basic type field listed above.

* Array resolves as a first element, even though array might be of a
  zero size.

* Pointers resolves based on non-NULL pointer value according rules
  listed above.

Example below demonstrates the concept:

```c
TYPEDEF_UNION (union_t,
	       VOID (intptr_t, non_serializable),
	       (intptr_t, int_value),
	       (double, dbl_value),
	       (char *, str_value),
	       (void *, ptr_value),
	       );

TYPEDEF_ENUM (union_discriminator_t,
	      (UD_INT, , "int_value"),
	      (UD_DBL, , "dbl_value"),
	      (UD_STR, , "str_value"),
	      (UD_PTR, , "ptr_value"),
	      );

TYPEDEF_STRUCT (tree_node_t,
		(union_t, value, , "discriminator"),
		(struct tree_node_t *, left),
		(struct tree_node_t *, right),
		);

TYPEDEF_STRUCT (tree_t,
		(union_discriminator_t, discriminator),
		(tree_node_t *, root),
		);
```

For declaration of anonymous union use keywords:

* `ANON_UNION (name, attributes)`
* `END_ANON_UNION (text_metadata, { pointer_on_resources_array }, resource_type, resource_array_size)`

All arguments for them are optional. Even though union is anonymous it
still require some **name** for serialization into self-descriptive
formats like XML, JSON or YAML. If name is not specified Metaresc will
auto-generate the name for it. Compiler specific `__attribute__ (())`
modifiers could be passed over **attributes** argument. Previous
example with anonymous union will look as follows:

```c
TYPEDEF_STRUCT (tree_node_t,
		ANON_UNION (value, __attribute__ ((packed))),
		(intptr_t, int_value),
		(double, dbl_value),
		(char *, str_value),
		(void *, ptr_value),
		END_ANON_UNION ("discriminator"),
		(struct tree_node_t *, left),
		(struct tree_node_t *, right),
		);
```

Metaresc also allows to make discriminator's resolution overrides for
individual declarations of union fields. For above example you may
want to have alternative type in which values discriminated with
`UD_STR` must not be serialized. This could be achieved in the
following way:

```c
TYPEDEF_STRUCT (single_linked_list_node_t,
		(union_t, value, , "discriminator",
		{ (mr_ud_override_t[]){ { UD_STR, "non_serializable"} } }, "mr_ud_override_t"),
		(struct tree_node_t *, next),
		);
```
Union field declaration should be augmented with an array of type
`mr_ud_override_t`. This type represents a tuple of integer value and
a string. First is a value of discriminator that require override and
second is name of the branch in union. In case of multiple overrides
you should also provide a size of this array. Example below
demonstrates a recommended approach:

```c
#define OVERRIDES				\
  (mr_ud_override_t[]){				\
    { UD_STR, "non_serializable"},		\
    { UD_PTR, "non_serializable"},		\
  }

TYPEDEF_STRUCT (double_linked_list_node_t,
		(union_t, value, , "discriminator",
		{ OVERRIDES }, "mr_ud_override_t", sizeof (OVERRIDES)),
		(struct tree_node_t *, prev),
		(struct tree_node_t *, next),
		);
```

Those overrides affect discriminators of integer types, booleans and
enums. Overrides also could be specified for pointers on unions and
arrays of unions. Unfortunately you can't declare overrides for
pointers on dynamic arrays, because both declarations use structured
resources of the field.

In case if union field doesn't have **_text\_metadata_** Metaresc will
automatically augment this field with discriminator formed based on
naming convention. The name of the union field with `_discriminator`
suffix will be set as **_text\_metadata_** if such field exists in any
other data type. You may use macro `MR_UNION_DISCRIMINATOR_FIELD()`
to form name of discriminator field for the future backward
compatibility purposes. Example as follows:
```c
TYPEDEF_STRUCT (discriminated_union_t,
		(union_t, value),
		(union_discriminator_t, value_discriminator),
		);

// Or you can use macro to properly form name for the discriminator field
TYPEDEF_STRUCT (discriminated_union_t,
		(union_t, value),
		(union_discriminator_t, MR_UNION_DISCRIMINATOR_FIELD (value)),
		);
```
Augmentation with union discriminator works for all types registered
in Metaresc including types derived from DWARF and `MR_ADD_TYPES()`.

#### Array declaration
Third argument **_suffix_** in the field's declaration may be used for
specification array dimensions. Metaresc is capable to distinguish
multi-dimensional arrays up to 4 dimensions. Higher orders of
dimensions are treated as four-dimensional arrays with aggregated
lower dimension. You could use intermediate wrapper types for proper
serialization of 5+ dimensional arrays.

```c
TYPEDEF_STRUCT (array_1d_t,
		(int, array, [2]));
TYPEDEF_STRUCT (array_4d_t,
		(int, array, [2][2][2][2]));
TYPEDEF_STRUCT (array_5d_t,
		(array_1d_t, array, [2][2][2][2]));
TYPEDEF_STRUCT (array_8d_t,
		(array_4d_t, array, [2][2][2][2]));
```

Each dimension is limited to 2<sup>32</sup> elements (uint32_t
type). If you need more than that most probably you're doing something
wrong.

Zero-size arrays are also supported. Type descriptor will have all
meta information for those fields, but serialization will omit them as
empty fields. C standard allows empty-size declaration at the end of
the structure. In Metaresc those fields could be declared as
non-serializable.

```c
TYPEDEF_STRUCT (array_t,
		(int, zero_size_array, [0]),
		VOID (int, empty_size_array, []));
```

Base type of array's declaration might be:
* C basic type (character, string, boolean, integer, float, complex)
* any other type declared within Metaresc (struct, enum, union,
function, char array)
* pointer on types listed above
* double pointers are not supported

**_text\_metadata_** and **resource** fields will be derived for
serialization of individual array's elements. This allows extended
semantics for arrays of unions:
* with **_text\_metadata_** you could define discriminators for unions
```c
TYPEDEF_UNION (union_t,
	       (bool, _bool),
	       (int, _int),
	       (float, _float));

TYPEDEF_STRUCT (array_t,
		(union_t, array, [2], "element_discriminator"),
		(bool, element_discriminator, , "discriminator for array elements"));
```
Example demonstrates array of two elements discriminated by boolean
value `element_discriminator`. `element_discriminator` is interpreted
as an integer index within union, i.e. both elements of the array will
be serialized as `_bool` or as `_int` respectively.

* with **resource** you could define overrides for union discriminators
```c
TYPEDEF_UNION (union_t,
	       (bool, _bool),
	       (int, _int),
	       (float, _float));

TYPEDEF_STRUCT (array_t,
		(union_t, array, [2], "element_discriminator", { (mr_ud_override_t[]){ { false, "_float" } } }, "mr_ud_override_t"),
		(bool, element_discriminator, , "discriminator for array elements"));
```
Example similar to previous one, but if `element_discriminator` is
equal to `false` union serialized as `_float`.
For fixed sized arrays you could serialize variable number elements. 
With **resource** you could define dynamic size for a single dimensional
array. Semantics is similar to pointers of variable size. You could
specify `size`/`count` field either via `offset` or as a name of the field.
```c
TYPEDEF_STRUCT (array_t,
		(int, array, [16], "static array allocated for a maximal possible size, but real utilization is defined	by 'size' field", { .offset = offsetof (array_t, size) }, "offset"),
		(size_t, size, , "dynamically limit serialization of a static array to a certain size"));
```
Dynamic array size specification could also be achieved with a naming
convention identical with pointers.
```c
TYPEDEF_STRUCT (array_t,
		(int, array, [16], "static array allocated for a maximal possible size, but real utilization is defined	by 'array_count field"),
		(size_t, MR_POINTER_COUNT_FIELD (array), , "dynamically limit serialization of a static array to a certain size"));
```

#### Text metadata and resource information
Text metadata is a user defined string that could be retrieved at
run-time through reflection API. This property is also used for union
fields discrimination (a way to identify at run-time which union branch
to use).

Resource information (_text\_metadata_, _{
pointer\_on\_resources\_array }_, _resource\_type_,
_resources\_array\_size_) is also available at run-time through
reflection API and is used for dynamic arrays size specification and
union discriminator overrides.

#### NULL-terminated strings vs character arrays
There are multiple notions for `char *` fields.
* The most common case is a NULL-terminated string.
* In some cases this pointer is considered as a pointer on a single
character.
* It is also possible that pointer should be considered as a pointer
on an array or characters of a certain length.

By default `char *` is classified by Metaresc as a NULL-terminated
string. For declaration of a pointer on a single character add
`.stype.mr_type = MR_TYPE_POINTER` at the end of field declaration
(separated by comma after any argument after **_text\_metadata_**).

```c
TYPEDEF_STRUCT (substr_t,
	(char *, str, /* suffix */, /* text metadata */, { .offset = offsetof (substr_t, length) }, "count_field_offset", .stype.mr_type = MR_TYPE_POINTER),
	VOID (size_t, length));
```

The same problem is applicable for the declaration of characters
array. In most cases this declaration implies limited length
NULL-terminated static string, but in some cases user might want to
serialize this field as an array of characters. Standard declaration
of the array will be considered as a second case. For limited length
NULL-terminated static strings add `.stype.mr_type =
MR_TYPE_CHAR_ARRAY, .stype.is_array = false` at the end of field
declaration. Example as follows:

```c
typedef char static_string_t[sizeof ("Metaresc")];

TYPEDEF_STRUCT (char_array_t,
		(char, array, [sizeof ("Metaresc")], "array of characters"),
		(char, inline_static_string, [sizeof ("Metaresc")],
		"inline static NULL-terminated string", .stype.mr_type = MR_TYPE_CHAR_ARRAY, .stype.is_array = false),
		(static_string_t, static_string, , "static NULL-terminated string"));
```

Serialization of this structure into C-init format produces the
following output.

```c
{
  .array = {
    'M',
    'e',
    't',
    'a',
    'r',
    'e',
    's',
    'c',
    '\000'
  },
  .inline_static_string = "Metaresc",
  .static_string = "Metaresc"
}
```

#### Pointers on character array types
A character array type such as `static_string_t` above needs no
extra declaration when it is used for fields of a structure. The size
of the field comes from the descriptor of the structure.

A pointer on a character array type needs a type descriptor of the
character array type. A descriptor of a pointer field knows only the
size of the pointer, and the size of the elements comes from the
descriptor of the type they have. Character array types are builtin
C types, so Metaresc does not have descriptors for them. Declare one
with the macro `MR_TYPEDEF_DESC_BI`, which produces descriptors for
builtin types. Without a descriptor the size of the elements is not
known, and the pointer is serialized as `NULL`.

```c
typedef char name_t[sizeof ("Metaresc")];
typedef char code_t[4];

MR_TYPEDEF_DESC_BI (name_t);

TYPEDEF_STRUCT (record_t,
		(name_t, name, , "char array field: no extra declaration needed"),
		(name_t *, aliases, , "pointer on char array: needs MR_TYPEDEF_DESC_BI (name_t)", { "aliases_count" }, "count_field_name"),
		(int, aliases_count),
		(code_t *, code, , "pointer on char array without descriptor"));
```

Serialization of `record_t` with `.aliases = (name_t[]){ "MR",
"reflect" }`, `.aliases_count = 2` and `.code = (code_t[]){ "abc" }`
into C-init format produces the following output. `code` is lost,
because `code_t` has no descriptor.

```c
{
  .name = "Metaresc",
  .aliases = (name_t[]){
    "MR",
    "reflect"
  },
  .aliases_count = 2,
  .code = NULL
}
```

`MR_TYPEDEF_DESC_BI` may be placed in a header next to the `typedef`.
Every compilation unit that includes the header gets its own copy of
the descriptor, and only the first one is registered.

#### Intersecting pointers
Pointers may refer to overlapping ranges of the same memory: slices of
one buffer, sliding windows, a pointer into the middle of an array that
another pointer owns. The serialization graph has to keep a single copy
of every element, so Metaresc resolves the intersections at save time and
restores them at load time.

##### How pointers are resolved at save

Every saved node is indexed by its address. Before the elements of a
pointer are saved, each of them is looked up in this index, and a node
with the same address and the same type (and the same union
discriminators) that was saved earlier is a match. The first element
of the pointer decides how the pointer is resolved:

- **Inside.** The earlier block, counted from the matched element to its
  end, is not shorter than the new pointer. The new pointer is saved as a
  reference to the matched node and no element is saved twice.
- **Extension.** The matched element belongs to an earlier pointer, but
  the new pointer goes beyond the end of its block. The earlier pointer
  is extended with the missing elements and the new pointer becomes a
  reference into it.
- **Merger.** The new pointer starts before an earlier pointer and
  reaches its first element while its own elements are being saved. The
  earlier pointer becomes a reference to its former first element and the
  new pointer owns the whole range.
- **Object saved after the pointer.** A pointer field that is saved before
  the object it points to (`.p = &x` for a field `x` that follows `p`
  in the same structure) becomes a reference, and the object stays in its
  place in the structure.

Other overlaps are not folded: the matched node must be the first element
of the earlier pointer. Strings are resolved in the same way, a repeated
string becomes a reference to the first one.

In a merger one of the two blocks has to change its parent. If the part
of the new pointer saved so far is not shorter than the earlier block, the
elements of the earlier block are re-parented to the new pointer.
Otherwise `merge_pointers_content` is used, and the diagram in its comment
shows that the swap of the two pointer nodes in the graph leaves the
nodes of the larger block untouched: the new pointer takes the slot of
the earlier one, the elements of the smaller block are re-parented to it
and linked in front of the larger block with a single `next` assignment,
and the earlier pointer in the slot of the new one becomes a reference to
its former first element. Either way only the smaller block is touched.

The size of the pointer in the document is not changed by the resolution:
`.head_count` of the example below stays 4 although the block of `head` has
grown to 6 elements.

##### Same pointer, different union branches

A pointer is matched with an earlier saved node only if the unions inside
it resolve to the same branches. The discriminator of a union may be
located higher in the hierarchy than the union (see [Union
declaration](#union-declaration)), so the same structure at the same
address can mean different things depending on the path that leads to it.
Then it is saved once for each distinct resolution.

In the example below the union `number` in `cell_t` is resolved by the
field `kind` of the `view_t` that points to the cell. Three views point
to one cell. The first two read it as a float, the third one as an
integer.

```c
#include <metaresc.h>

TYPEDEF_UNION (number_t,
	       (int32_t, as_int),
	       (float, as_float),
	       );

TYPEDEF_STRUCT (cell_t,
		(number_t, number, , "kind"),
		);

TYPEDEF_STRUCT (view_t,
		(char *, kind),
		(cell_t *, cell),
		);

TYPEDEF_STRUCT (views_t,
		(view_t, first),
		(view_t, second),
		(view_t, third),
		);

int main (int argc, char * argv[])
{
  cell_t cell = { .number.as_float = 1 };
  views_t views = {
    .first = { "as_float", &cell },
    .second = { "as_float", &cell },
    .third = { "as_int", &cell },
  };

  MR_PRINT ("views = ", (views_t, &views));

  char * json = MR_SAVE_JSON (views_t, &views);
  views_t loaded;
  if (MR_SUCCESS == MR_LOAD_JSON (views_t, json, &loaded))
    {
      MR_PRINT ("first and second share the cell: ", (int)(loaded.first.cell == loaded.second.cell), "\n");
      MR_PRINT ("first and third share the cell: ", (int)(loaded.first.cell == loaded.third.cell), "\n");
      MR_FREE_RECURSIVELY (views_t, &loaded);
    }
  MR_FREE (json);
  return (EXIT_SUCCESS);
}
```

Output:
```
views = {
  .first = {
    .kind = /* ref_idx = 3 */ "as_float",
    .cell = (cell_t[]){
      /* ref_idx = 5 */ {
        .number = {
          .as_float = 1
        }
      }
    }
  },
  .second = {
    .kind = /* ref_content = 3 */ NULL,
    .cell = /* ref = 5 */ NULL
  },
  .third = {
    .kind = "as_int",
    .cell = (cell_t[]){
      {
        .number = {
          .as_int = 1065353216
        }
      }
    }
  }
}
first and second share the cell: 1
first and third share the cell: 0
```

- `second.cell` is resolved to the same branch as `first.cell`, so it is
  a reference to node `5` and no data is saved twice (`kind` of the
  second view is also a reference to the equal string literal);
- `third.cell` has the same address and type, but its union resolves to
  `as_int` in this context, so the cell is saved again with the other
  branch: `1065353216` is the bit pattern of the float `1`;
- the loaded object keeps this structure: `first` and `second` share one
  cell, and `third` gets its own copy. A change of one cell after the load
  does not change the other.

##### Validation of pointer sizes at load

The loaded object is traversed later by save, copy and free, which trust the
size fields. So the loader checks every pointer after the document is
parsed:

- a pointer that owns a block must have a size or count field equal
  to the number of loaded elements. Otherwise the load fails with
  "Size field declares ... bytes, but loaded data has ... bytes";
- a pointer that is a reference must fit into the block it refers
  to, measured from the referenced element to the end of the block;
- a pointer without a size field owns exactly one element.

After the extension or the merger the block holds more elements than the
size field declares, so a document saved from such pointers is rejected.
The example loads the same document with serializable and with `VOID`
size fields:

```c
#include <metaresc.h>

TYPEDEF_STRUCT (window_t,
		(int *, head),
		(size_t, head_count),
		(int *, tail),
		(size_t, tail_count),
		);

TYPEDEF_STRUCT (void_window_t,
		(int *, head),
		VOID (size_t, head_count),
		(int *, tail),
		VOID (size_t, tail_count),
		);

int main (int argc, char * argv[])
{
  int data[] = { 0, 1, 2, 3, 4, 5 };
  window_t window = { .head = &data[0], .head_count = 4, .tail = &data[2], .tail_count = 4, };
  void_window_t void_window = { .head = &data[0], .head_count = 4, .tail = &data[2], .tail_count = 4, };

  MR_PRINT ("window = ", (window_t, &window));
  char * json = MR_SAVE_JSON (window_t, &window);
  MR_PRINT ("json = ", json);

  window_t loaded;
  mr_status_t status = MR_LOAD_JSON (window_t, json, &loaded);
  MR_PRINT ("load with size fields: ", (mr_status_t, &status));
  MR_FREE (json);

  json = MR_SAVE_JSON (void_window_t, &void_window);
  void_window_t void_loaded;
  status = MR_LOAD_JSON (void_window_t, json, &void_loaded);
  MR_PRINT ("load with VOID size fields: ", (mr_status_t, &status));
  if (MR_SUCCESS == status)
    {
      MR_PRINT ("head_count = ", void_loaded.head_count, "\n");
      MR_PRINT ("tail_count = ", void_loaded.tail_count, "\n");
      MR_PRINT ("tail - head = ", (int)(void_loaded.tail - void_loaded.head), "\n");
      MR_FREE_RECURSIVELY (void_window_t, &void_loaded);
    }
  MR_FREE (json);
  return (EXIT_SUCCESS);
}
```

Output:
```
window = {
  .head = (int32_t[]){
    0,
    1,
    /* ref_idx = 5 */ 2,
    3,
    4,
    5
  },
  .head_count = 4,
  .tail = /* ref = 5 */ NULL,
  .tail_count = 4
}
json = {
  "head": [
    0,
    1,
    2,
    3,
    4,
    5
  ],
  "head_count": 4,
  "tail": 5,
  "tail_count": 4
}
load with size fields: MR_FAILURE
load with VOID size fields: MR_SUCCESS
head_count = 6
tail_count = 0
tail - head = 2
```

The load with the size fields fails because the loader finds 6 elements
for `head` and `head_count` is 4 (the message goes to the log). The
pointer `tail` is saved as a reference to node `5` of the graph.

##### Workaround: VOID size fields

A size or count field declared with `VOID` is not saved, so the document
cannot disagree with the data. The loader does not compare it, but sets it
from the loaded data: the number of bytes for a size field and the number
of elements for a count field. Save still reads the field to learn the
size of the pointer, so the application keeps it up to date before saving.

Please note that:

- the field is set only for a pointer that owns a block, `head_count`
  becomes 6. A pointer that is a reference (`tail`) does not get its
  size back, `tail_count` stays 0, and the application must recompute it
  (here as `head_count - (tail - head)`);
- a `VOID` size field of a reference pointer is not compared with the
  referenced block either, so nothing checks that the application
  recomputes it correctly;
- for a type that can not be changed make the fields void at run time
  with `mr_type_void_fields ("window_t", "head_count", "tail_count")`
  (see [How to make certain field in type non-serializable](#how-to-make-certain-field-in-type-non-serializable));
- if the pointers never extend each other, keep serializable size fields:
  they are validated, and they make a document self-describing.

### Union type declaration
Union declaration is matching structure type declaration on 100%. Use
macro `TYPEDEF_UNION` for union type declaration. Everything that
works for structures works for unions, including transparent unions.

### Enumeration type declaration
Macro `TYPEDEF_ENUM` works for enumeration types declaration. First
argument of the macro is a type name and the rest are enumeration
values. For enumeration values you can use either simplified semantics
or extended variant.

(name, _value\_assignment_, _text\_metadata_, { _pointer\_on\_resources\_array_ }, _resource\_type_, _resource\_array\_size_)

All arguments except the first one are optional. Example below
demonstrates the use of the macro:

```c
TYPEDEF_ENUM (color_t, ATTRIBUTES (__attribute__ ((packed))),
              RED,           /* auto-enumerated and becomes 0 */
              (ORANGE),      /* auto-enumerated and becomes 1 */

              (YELLOW, = 2), /* explicitly set to 2 */
              (GREEN,  = 3,  "set to 3 - this is a textual meta info"),
              (BLUE, ,  "auto-enumerated", { "a void pointer for arbitrary resource" }),

              (PURPLE, , "auto-enumerated", { "next argument is a type of this poiner" }, "string"),
              (PINK, /* auto-enumerated */, /* no meta */, { (color_t[]){ PINK } }, "color_t" /* type itself might be used for initialization of resource */),
              (BROWN, /* auto-enumerated */, /* no meta */, { (color_t[]){ RED, ORANGE, YELLOW, GREEN, BLUE, PURPLE, PINK, BROWN } }, "color_t", 8 * sizeof (color_t) /* size of resource array */) /* trailing comma is optional */
              );
```

### Function pointer type declaration
For declaration of function types use macro `TYPEDEF_FUNC`. Here is an
example of the usage:

```c
TYPEDEF_FUNC (int, compar_fn_t, (const void * /* x */, const void * /* y */));
```

Declaration of function type in C language optionally accepts names of
the argument. Unfortunately with Metaresc types only must be
used. Types of return value and all arguments are stored in type
descriptor and are available for introspection at run time.

### Metadata and resources definition for types
All type declaration macros accepts keyword `ATTRIBUTES` as an
argument at any position. This keyword must be followed with a list of
parameters in parentheses.

```c
ATTRIBUTES (attributes, text_metadata, { pointer_on_resources_array }, resource_type, resource_array_size)
```

`attributes` is a token that will be used at type declaration. As an
example this might be `__attribute__ ((packed, aligned (64)))`. The
rest is a metadata that is stored in type desriptor and is accessible
for introspection at run time. The structure of this metadata is
identical to metadata of struct/union fields.

All arguments for `ATTRIBUTES` are positional and optional.

## Known limits

The numbers of nesting depth and time below were measured on macOS on
arm64 with clang and the default stack of 8 MiB. They depend on the
machine and on the versions of the parsing libraries.

### Types declaration

| What | Limit |
|------|-------|
| Fields of a structure or of a union, values of an enumeration | 253 in one declaration, 252 if the type has `ATTRIBUTES`. A longer declaration does not compile. Configure with `--enable-pp-depth` to raise the preprocessor depth, 256 by default. With a depth of 512 a structure of 300 fields compiles, but one of 500 fields is too large for clang. |
| Dimensions of an array | 4. An array with more dimensions is saved and loaded, but the dimensions after the third one are merged into the fourth: `int a[2][3][2][3][5]` is written as `int a[2][3][2][15]`. |

### Serialization graph

| What | Limit |
|------|-------|
| Nodes of a graph and reference indexes of a document | Indexes are 32 bit unsigned integers, so there are less than 2<sup>32</sup> nodes. The number of nodes is not checked while saving. A node takes 48 bytes, so memory usually runs out first. A document with a bigger reference index is rejected. |
| Size of an array addressed by a pointer | Sizes of blocks are 32 bit unsigned integers (`mr_size_t`), less than 4 GiB. |

### Parsed documents

| What | Limit |
|------|-------|
| Size of a CINIT, JSON, SCM or XML1 document | Limited by the memory: the loaders work on a copy of the document. Tested with documents larger than 4 GiB. A string value or a name of an enumeration value must start in the first 64 GiB of a document, as its offset takes 36 bits, otherwise the document is rejected. |
| Size of an XML2 document | Less than 2 GiB with `MR_LOAD_XML2`: `xmlParseMemory` takes the length as `int`. |
| Length of a string value in a CINIT, JSON, SCM or XML1 document | 268435455 characters (256 MiB - 1) as written in the document, so every escape sequence counts with all its characters. A longer value is rejected. XML2 and YAML do not have this limit. |
| Length of a string in XDR | Less than 2<sup>32</sup> - 1. |
| Name of a function in a CINIT, JSON, SCM or XML1 document | 63 characters. A function with a longer name is saved, but can not be loaded back. XML2, YAML and XDR load longer names. |

### Nesting depth

A linked list is a document nested as deep as the list is long.

| Format | Linked list that can be loaded |
|--------|--------------------------------|
| CINIT, JSON, SCM, XML1 | Tested with 1000000 nodes. |
| XML2 | 128 nodes with `MR_LOAD_XML2`, as libxml2 limits the depth of a document to 256 elements. Longer lists load if the document is parsed with `xmlReadMemory` and the option `XML_PARSE_HUGE` and is loaded with `MR_LOAD_XML2_NODE` (tested with 3000 nodes). |
| YAML | The time of a load grows quadratically with the depth: about 2 seconds for 10000 nodes and 36 seconds for 40000 nodes. |
| XDR | About 15000 nodes. The loader is recursive, and a deeper document overflows the stack. |

## Build time and binary size

Every compilation unit that includes a header with `TYPEDEF_*`
declarations generates a type descriptor for each of these types, so
the cost of Metaresc is paid per unit and per type. The directory
`huge_enterprise_app` measures it: `test.sh` generates N headers, each
with one structure of three fields, N sources that include their own
header and `main.c` that includes all N headers. It builds the
application in two variants and reports build time, size of the binary
and start time:

- *simple* is the default mode, every unit generates descriptors;
- *optimized* is built with `-DMR_MODE=PROTO`, every unit gets the
  plain C declaration of the types and no descriptors.

### Measurements

The numbers come from one pass of `test.sh` on master (0acb66f),
gcc, no optimization of the application, in an aarch64 Linux
container with 10 CPUs and 8 GiB of memory. The library itself was
built with `-O2`. The builds ran with `make -j2`: with the script's
own `-j` equal to the number of CPUs the compiler was killed for lack
of memory. The application starts in 0.00 s in every case, so only
build time and size are shown. The run is a single pass, not an
average, so differences of a few percent are noise.

| Files | Simple build, s | Simple size, KiB | Optimized build, s | Optimized size, KiB |
|------:|----------------:|-----------------:|-------------------:|--------------------:|
|     1 |            1.30 |            809.9 |               0.99 |                68.8 |
|     2 |            1.91 |            814.3 |               1.77 |                68.9 |
|     4 |            3.33 |            829.4 |               5.24 |                69.1 |
|     8 |            7.03 |            948.9 |               5.34 |                69.6 |
|    16 |           12.96 |           1224.1 |              10.10 |                70.5 |
|    32 |           38.64 |           2431.8 |              19.97 |                72.3 |
|    64 |          141.93 |           7159.9 |              53.61 |                75.9 |
|   128 |          484.18 |          25804.0 |             186.19 |                83.2 |
|   256 |          failed |                - |             670.97 |                97.7 |

The simple build of 256 files failed: the compiler was killed for lack
of memory while compiling `main.c`, the unit that includes all 256
headers.

### Overview

- Binary size grows faster than the number of types in the simple
  build: 7 MiB for 64 files and 25 MiB for 128. Every unit carries
  descriptors for all types it includes, and `main.c` includes all of
  them. In the optimized build the binary grows by about 0.1 KiB per
  file.
- Build time also grows faster than the number of files in both
  variants (about 3.4 times per doubling of the number of files above
  32 in the simple build and about 3.6 times in the optimized one),
  because of the unit that includes every header. The optimized build
  is 2.6 times faster than the simple one for 64 and 128 files.
- A single unit that sees hundreds of types needs gigabytes of memory
  for the compiler in the default mode.

### Recommendation

- Include only the headers a unit uses. A header that includes every
  type of the project is the worst case for both compile time and
  memory.
- Compile units that only use the declarations of the types, and do
  not need serialization or introspection, with `MR_MODE` defined as
  `PROTO`. The type descriptors of a type are registered by the units
  that are compiled in the default mode, so at least one linked unit
  that includes the type's header must be compiled this way for the
  type to be serializable.
- Do not run `make` with a job for every CPU on a project with huge
  generated units; limit the number of jobs by the memory of the
  machine (`-j2` for 8 GiB in this benchmark).
- Run `huge_enterprise_app/test.sh` on your own hardware before
  deciding. It needs Linux (`/proc/cpuinfo`, `stat --format`), bash,
  `bc`, GNU `time`, and `libmetaresc.a` built in `src/.libs`.

## Extra features

Introspection of data structures allows to reconstruct a graph of
individual objects and references between them. Graph
representation enables a set of extra features, such as: 
- [Deep copy](#deep-copy)
- [Recursive memory deallocation](#recursive-memory-deallocation)
- [Objects hashing](#objects-hashing)
- [Comparison of structures](#comparison-of-structures)
- [Generic sorting](#generic-sorting)

### Deep copy
`MR_COPY_RECURSIVELY` is similar to `MR_LOAD_*` macros. It may take
2 or 3 arguemnts and semantics of those arguments is the same as for
`MR_LOAD_*` macros. The source (`src`) in this case is a pointer on
original structure. All non-void pointers and strings will be
allocated with `MR_CALLOC` and copied from the original source. Cross
references will be restored identically to origin.

Example below demonstrates a deep copy of a binary tree.

```c
#include <metaresc.h>

TYPEDEF_STRUCT (tree_node_t,
		(char *, value),
		(tree_node_t *, left),
		(tree_node_t *, right),
		);
  
int main (int argc, char * argv[])
{
  tree_node_t root = {
    "root",
    (tree_node_t[]){ { "left" } },
    (tree_node_t[]){ { "right" } },
  };
  
  tree_node_t copy3, copy2 = MR_COPY_RECURSIVELY (tree_node_t, &root);
  mr_status_t status = MR_COPY_RECURSIVELY (tree_node_t, &root, &copy3);
  MR_PRINT ("copy2 = ", (tree_node_t, &copy2),
  	    "status = ", (mr_status_t, &status),
	    "copy3 = ", (tree_node_t, &copy3));
  MR_FREE_RECURSIVELY (tree_node_t, &copy2);
  MR_FREE_RECURSIVELY (tree_node_t, &copy3);
  return (EXIT_SUCCESS);
}
```

### Recursive memory deallocation
Macro `MR_FREE_RECURSIVELY` requires two arguments `(type,
pointer)`. Underlying function call traverse through the graph and
frees all non-NULL pointers and strings. Deallocation of the top level
object is a duty of a calling function. Example above demonstrates the
usage of this macro. As a result of execution of this code all memory
blocks allocated by `MR_COPY_RECURSIVELY` are freed by
`MR_FREE_RECURSIVELY`. Valgrind memory check as follows:

```console
==9190== Memcheck, a memory error detector
==9190== Copyright (C) 2002-2012, and GNU GPL'd, by Julian Seward et al.
==9190== Using Valgrind-3.8.1 and LibVEX; rerun with -h for copyright info
==9190== Command: ./examples/.libs/type_prefixes
==9190== 
copy2 = {
  .value = "root",
  .left = (tree_node_t[]){
    {
      .value = "left",
      .left = NULL,
      .right = NULL
    }
  },
  .right = (tree_node_t[]){
    {
      .value = "right",
      .left = NULL,
      .right = NULL
    }
  }
}
status = MR_SUCCESS
copy3 = {
  .value = "root",
  .left = (tree_node_t[]){
    {
      .value = "left",
      .left = NULL,
      .right = NULL
    }
  },
  .right = (tree_node_t[]){
    {
      .value = "right",
      .left = NULL,
      .right = NULL
    }
  }
}
==9190== 
==9190== HEAP SUMMARY:
==9190==     in use at exit: 0 bytes in 0 blocks
==9190==   total heap usage: 167 allocs, 167 frees, 67,699 bytes allocated
==9190== 
==9190== All heap blocks were freed -- no leaks are possible
==9190== 
==9190== For counts of detected and suppressed errors, rerun with: -v
==9190== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 2 from 2)
```

### Objects hashing
Macro `MR_HASH_STRUCT` takes two arguments `(type, pointer)` and
returns unsigned integer value of type
`mr_hash_value_t`. Non-serializable fields (declared as `VOID ()` or
of types not known to Metaresc) are not used for hashing. Typed
pointers and strings are hashed based on content value, but not a
pointer value. Copies derived by `MR_COPY_RECURSIVELY` have identical
hash values as an original object. A `NULL` pointer is reported as an
error and its hash value is zero.

Example below demonstrates that structures with equal content have
equal hash values:

```c
#include <metaresc.h>

TYPEDEF_STRUCT (mr_div_t,
                int quot,
                int rem,
                );

int main ()
{
  mr_div_t a = { 1, 2 }, b = { 1, 3 }, c = { 1, 2 };
  MR_PRINT ("a = ", (mr_div_t, &a),
            "hash (a) = ", MR_HASH_STRUCT (mr_div_t, &a), "\n",
            "b = ", (mr_div_t, &b),
            "hash (b) = ", MR_HASH_STRUCT (mr_div_t, &b), "\n",
            "c = ", (mr_div_t, &c),
            "hash (c) = ", MR_HASH_STRUCT (mr_div_t, &c), "\n");
  return (EXIT_SUCCESS);
}
```

The output of this program is:

```c
a = {
  .quot = 1,
  .rem = 2
}
hash (a) = 9
b = {
  .quot = 1,
  .rem = 3
}
hash (b) = 10
c = {
  .quot = 1,
  .rem = 2
}
hash (c) = 9
```

### Comparison of structures
`MR_CMP_STRUCTS` is a macro that has 3 arguments: `(type, pointer1,
pointer2)`. It takes two pointers of the same type and returns an
integer value that represents the result of the structure
comparison. Non-serializable fields are not used for comparison. A
`NULL` pointer is reported as an error, once per comparison, and is less
than any other pointer.

Example below compares the same structures as in the hashing example:

```c
#include <metaresc.h>

TYPEDEF_STRUCT (mr_div_t,
                int quot,
                int rem,
                );

int main ()
{
  mr_div_t a = { 1, 2 }, b = { 1, 3 }, c = { 1, 2 };
  MR_PRINT ("a = ", (mr_div_t, &a),
            "b = ", (mr_div_t, &b),
            "c = ", (mr_div_t, &c),
            "cmp (a, b) = ", MR_CMP_STRUCTS (mr_div_t, &a, &b), "\n",
            "cmp (a, c) = ", MR_CMP_STRUCTS (mr_div_t, &a, &c), "\n");
  return (EXIT_SUCCESS);
}
```

The output of this program is:

```c
a = {
  .quot = 1,
  .rem = 2
}
b = {
  .quot = 1,
  .rem = 3
}
c = {
  .quot = 1,
  .rem = 2
}
cmp (a, b) = -1
cmp (a, c) = 0
```

### Generic sorting

### Structure of serialization graph
`MR_SAVE` mr_ptrs_dfs

### Access and structure of type descriptor
`mr_get_td_by_name`

### Access and structure of field descriptor
`mr_get_fd_by_name`

### Enumerations metadata
`mr_get_enum_by_value` `mr_get_enum_by_name`

## Internals

### Error handling

A save macro returns `NULL` (`MR_SAVE_XDR` returns `MR_FAILURE`) and a
load macro returns `MR_FAILURE` if it fails. The 2 arguments form of a
load macro returns a structure filled with zeros. A save of a `NULL`
pointer is a failure.

Every failed call reports one message with the log level `MR_LL_ERROR`
or `MR_LL_FATAL` (out of memory), which names the cause. A successful
call reports no errors. Messages of the level `MR_LL_WARN` tell about
oddities, for example a truncated string or an unknown XML entity, and
the call may still succeed. Libraries that parse XML and YAML may print
messages of their own.

By default messages of the level `mr_conf.log_level` and above are
printed to `stderr`. A function of the type `mr_msg_handler_t` assigned
to `mr_conf.msg_handler` receives all messages instead, and
`mr_message_format()` makes the text of a message from its
`message_id` and `args`.

### Memory allocation

### How to make certain field in type non-serializable
```c
mr_type_void_fields (type_name, field_name, ...);
```

`mr_type_void_fields` marks fields of an already registered type as
`VOID` at run time, as if they were declared with the keyword `VOID`
(see [Non-serializable fields](#non-serializable-fields)). It is meant
for types that can not be edited: types of other libraries, types
imported from DWARF or with `MR_ADD_TYPES()`.

- The first argument is the name of the type. The type must be
  registered, i.e. declared with the Metaresc macros or imported.
- The rest of the arguments are the names of the fields that should
  be marked as `VOID`. At least one field name is required; a call with
  the type name only does not compile. All arguments must be string
  literals, this is checked at compile time.
- An unknown type or an unknown field is reported with the log level
  `MR_LL_WARN` and skipped, the other fields of the list are still
  processed. A field that is already `VOID` is left as is.
- The change is global for the process: it modifies the descriptor of the
  type, so serialization skips the field from the moment of the call. Call it before the type is used and
  not from concurrent threads.
- The data of the field is still in the object and the library still can
  read it. This is what makes a `VOID` size or count field of a pointer
  work (see [Workaround: VOID size fields](#workaround-void-size-fields)).

Example:

```c
#include <metaresc.h>

TYPEDEF_STRUCT (account_t,
		(char *, name),
		(int, balance),
		(int, session),
		);

int main (int argc, char * argv[])
{
  account_t account = { .name = "alice", .balance = 10, .session = 42, };
  MR_PRINT ("before = ", (account_t, &account));

  mr_type_void_fields ("account_t", "session", "no_such_field");
  MR_PRINT ("after = ", (account_t, &account));

  mr_type_void_fields ("no_such_type", "session");
  return (EXIT_SUCCESS);
}
```

Output:
```
before = {
  .name = "alice",
  .balance = 10,
  .session = 42
}
after = {
  .name = "alice",
  .balance = 10
}
```

### Formatted output to a resizable array
`mr_ra_printf`

### Indexing framework

