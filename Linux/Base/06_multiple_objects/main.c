#include "functions.h"

long experiment_entry(void)
{
    long result = add(10, 10);

    result = multiply(result, 2);

    return result + 2;
}
