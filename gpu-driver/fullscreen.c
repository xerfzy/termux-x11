/* Makes the first window cover the whole screen, and keeps it so when the screen is turned.
 * Termux:X11 has no window manager which would do it. Started by gpu-direct right before the program,
 * whose process is then the parent of this one. Ends with that process. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <xcb/xcb.h>

static xcb_window_t find(xcb_connection_t *c, xcb_window_t root)
{
	xcb_query_tree_reply_t *q = xcb_query_tree_reply(c, xcb_query_tree(c, root), NULL);
	xcb_window_t found = 0;

	for (int i = 0; q && !found && i < xcb_query_tree_children_length(q); i++) {
		xcb_window_t w = xcb_query_tree_children(q)[i];
		xcb_get_window_attributes_reply_t *a =
			xcb_get_window_attributes_reply(c, xcb_get_window_attributes(c, w), NULL);
		if (a && a->map_state == XCB_MAP_STATE_VIEWABLE && !a->override_redirect)
			found = w;
		free(a);
	}
	free(q);
	return found;
}

static void cover(xcb_connection_t *c, xcb_window_t w, unsigned int width, unsigned int height)
{
	const uint32_t box[4] = { 0, 0, width, height };

	xcb_configure_window(c, w, XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y |
			     XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, box);
	xcb_flush(c);
	printf("screen %ux%u\n", width, height);
	fflush(stdout);
}

/* Covers the screen with one window until that is gone. False if there is none or the display is lost. */
static int follow(xcb_connection_t *c, xcb_window_t root, pid_t program)
{
	const uint32_t events = XCB_EVENT_MASK_STRUCTURE_NOTIFY;
	xcb_generic_event_t *e;
	xcb_window_t w = 0;

	for (int i = 0; i < 500 && !w && getppid() == program; i++) {
		w = find(c, root);
		if (!w)
			usleep(20000);
	}
	if (!w)
		return 0;
	xcb_change_window_attributes(c, w, XCB_CW_EVENT_MASK, &events);

	xcb_get_geometry_reply_t *g = xcb_get_geometry_reply(c, xcb_get_geometry(c, root), NULL);
	if (!g)
		return !xcb_connection_has_error(c); /* gone already */
	cover(c, w, g->width, g->height);
	free(g);

	while ((e = xcb_wait_for_event(c))) {
		int type = e->response_type & 0x7f;
		const xcb_configure_notify_event_t *n = (const void *)e;
		int gone = type == XCB_DESTROY_NOTIFY && ((const xcb_destroy_notify_event_t *)e)->window == w;

		if (type == XCB_CONFIGURE_NOTIFY && n->window == root)
			cover(c, w, n->width, n->height);
		free(e);
		if (gone)
			return 1;
	}
	return 0;
}

int main(void)
{
	const uint32_t events = XCB_EVENT_MASK_STRUCTURE_NOTIFY;
	pid_t program = getppid();
	xcb_connection_t *c = xcb_connect(NULL, NULL);

	/* The display starts anew when its last program has ended, and takes no connections for a moment. */
	for (int i = 0; i < 250 && xcb_connection_has_error(c) && getppid() == program; i++) {
		xcb_disconnect(c);
		usleep(20000);
		c = xcb_connect(NULL, NULL);
	}
	if (xcb_connection_has_error(c)) {
		fputs("no display\n", stderr);
		return 1;
	}
	xcb_window_t root = xcb_setup_roots_iterator(xcb_get_setup(c)).data->root;
	xcb_change_window_attributes(c, root, XCB_CW_EVENT_MASK, &events);

	/* The window found first may belong to a program which is just ending, so look again when it is gone. */
	while (follow(c, root, program))
		;
	xcb_disconnect(c);
	return 0;
}
