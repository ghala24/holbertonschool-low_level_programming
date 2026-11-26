#include "function_pointers.h"

/**
 * int_index - Searches for an integer in an array.
 * @array: Array to search.
 * @size: Number of elements.
 * @cmp: Comparison function.
 * Return: First matching index, or -1.
 */
int int_index(int *array, int size, int (*cmp)(int))
{
	int i;

	if (array == NULL || cmp == NULL || size <= 0)
		return (-1);

	i = 0;
	while (i < size)
	{
		if (cmp(array[i]) != 0)
			return (i);
		i++;
	}
	return (-1);
}
