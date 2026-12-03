#include "lists.h"
#include <stdlib.h>

/**
 * free_list - Frees a linked list.
 * @head: Pointer to the first node.
 */
void free_list(list_t *head)
{
	list_t *next;

	while (head != NULL)
	{
		next = head->next;
		free(head->str);
		free(head);
		head = next;
	}
}
