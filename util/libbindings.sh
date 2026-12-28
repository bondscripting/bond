#!/bin/bash

make bondc || exit 1

cd lib/include || exit 1

for file in *.bond
do
	name=$(basename "${file/%.bond/}")

	# The native functions of a library with this header are bound with BindNative.
	nativeArgs=()
	if [ -f "../../source/private/lib${name}natives.h" ]
	then
		nativeArgs=(-t "private/lib${name}natives.h")
	fi

	../../build/bin/bondc -c "../../source/lib${name}bindings.cpp" -h "../../include/bond/api/lib${name}.h" -i "bond/api/lib${name}.h" -b "Bond::${name^^}_BINDING_COLLECTION" -e "BOND_API" -x "bond/conf.h" "${nativeArgs[@]}" "$file"
done
