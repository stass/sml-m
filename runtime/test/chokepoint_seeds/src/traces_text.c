/* A seed of the text queue's chokepoint: a source of the engine that gives what an
 * app says to the trace, which chokepoint_check.rb must refuse. */

#include "smlmicro.h"

void	trace_text(const smlm_engine_t *e, smlm_app_id_t app,
    const smlm_port_t *port);

void
trace_text(const smlm_engine_t *e, smlm_app_id_t app, const smlm_port_t *port)
{
	smlm_text_item_t item;

	if (smlm_text_next(e, app, &item))
		(void)port->trace(port->ctx, item.first, item.first_bytes);
}
