"""Apply the control-only hooks to this build environment's pinned dependencies."""
from pathlib import Path
Import("env")
libs = Path(env.subst("$PROJECT_LIBDEPS_DIR/$PIOENV"))

def replace_once(path, before, after):
    text = path.read_text()
    if text.count(after) == 1:
        return
    if text.count(before) != 1:
        raise RuntimeError(f"Unexpected pinned source: {path}")
    path.write_text(text.replace(before, after))

def apply_patch(root, patch):
    """Apply each hunk of a unified diff exactly once; an already applied hunk is skipped.
    Any other mismatch with the pinned source fails the build."""
    path, hunk = None, None
    def finish():
        if hunk is None: return
        old = "".join(l[1:] for l in hunk if l[0] in " -")
        new = "".join(l[1:] for l in hunk if l[0] in " +")
        replace_once(path, old, new)
    for line in patch.read_text().splitlines(keepends=True):
        if line.startswith("--- a/"):
            finish(); hunk = None
        elif line.startswith("+++ b/"):
            path = root / line[6:].strip()
        elif line.startswith("@@"):
            finish(); hunk = []
        elif hunk is not None and line[:1] in (" ", "+", "-"):
            hunk.append(line)
        elif hunk is not None and line.strip() == "":
            hunk.append(" " + line)
    finish()

# Upstream security fixes for the pinned HomeKit library; see patches/*.patch.
for patch in sorted((Path(env.subst("$PROJECT_DIR")) / "patches").glob("hap-*.patch")):
    apply_patch(libs / "HomeKit-ESP8266", patch)

hap = libs / "HomeKit-ESP8266/src/arduino_homekit_server.cpp"
# The experimental hook adds two more declarations before the function.
# Recognize the existing declaration even after those insertions.
if 'extern "C" int og_bench_target(double);' not in hap.read_text():
    replace_once(hap, "HAPStatus process_characteristics_update(",
        'extern "C" homekit_characteristic_t target;\nextern "C" int og_bench_target(double);\nHAPStatus process_characteristics_update(')
replace_once(hap, "if (ch->valid_values.count) {\n\t\t\t\tbool matches", """if (ch == &target) {
                if (cJSON_GetObjectItem(j_ch, "ev")) return HAPStatus_InvalidValue;
                return static_cast<HAPStatus>(og_bench_target(j_value->type == cJSON_True ? 1 : value));
            }
            if (ch->valid_values.count) {
                bool matches""")
replace_once(hap, "json_uint8(json1, statuses[i]);", "json_integer(json1, statuses[i]);")
if env.subst("$PIOENV") != "sensor_page":
    garage = libs / "garagelib/garagelib.cpp"
    replace_once(garage, "namespace SecPlusCommon {", 'extern "C" bool og_bench_allows_press(uint32_t now);\nnamespace SecPlusCommon {')
    replace_once(garage, "const bool overdue=release_pending", """if (press && !og_bench_allows_press(now)) {
                            while (buf.get_size()) buf.pop();
                            ++expired_commands;
                            return;
                        }
                        const bool overdue=release_pending""")

# The HAP service instance keeps its accessory name when the LAN hostname changes.
replace_once(hap, "void homekit_mdns_init(homekit_server_t *server) {",
    'extern "C" const char *og_mdns_hostname(const char *accessoryName);\nvoid homekit_mdns_init(homekit_server_t *server) {')
replace_once(hap, 'ERROR("Invalid accessory declaration: " "no Model characteristic in AccessoryInfo service");\n\t\treturn;\n\t}\n',
    'ERROR("Invalid accessory declaration: " "no Model characteristic in AccessoryInfo service");\n\t\treturn;\n\t}\n\n\tconst char *hostname = og_mdns_hostname(name->value.string_value);')
for indent in ("\n\t", "\n\t\t"):
    replace_once(hap, indent + "MDNS.begin(name->value.string_value, staIP);",
                 indent + "MDNS.begin(hostname, staIP);")
replace_once(hap, "WiFi.hostname(name->value.string_value);", "WiFi.hostname(hostname);")

if env.subst("$PIOENV") == "experimental":
    # The cached state also follows local writes. Publish auxiliary state
    # only from a validated status frame received from the opener.
    replace_once(garage, "#include <secplus.h>", """#include <secplus.h>
extern "C" void og_observed_lamp_lock(bool,bool);
extern "C" bool og_allow_aux(bool,bool,uint32_t);
extern "C" bool og_allow_s1(uint8_t,uint32_t);""")
    replace_once(garage,"state.light_state = (data >> 25) & 0x1;",
                 "state.light_state = (data >> 25) & 0x1;\n                        if (from_bus) og_observed_lamp_lock(state.light_state,state.lock_state);")
    replace_once(garage,"const bool door=cmd==Command::DOOR_ACTION;","""if ((cmd==Command::LIGHT || cmd==Command::LOCK) &&
                        !og_allow_aux(cmd==Command::LOCK, ((data>>8)&3)==1, now)) {
                        buf.pop(); ++expired_commands; return;
                    }
                    const bool door=cmd==Command::DOOR_ACTION;""")
    replace_once(garage,"const uint8_t press=pending_press; pending_press=0;","""const uint8_t press=pending_press; pending_press=0;
                    if (!og_allow_s1(press,now)) { ++expired_commands; return; }""")
    replace_once(hap,"extern \"C\" int og_bench_target(double);", """extern "C" int og_bench_target(double);
extern "C" homekit_characteristic_t lamp, remoteLock;
extern "C" int og_aux_write(bool,double);""")
    replace_once(hap,"h_value = HOMEKIT_BOOL_CPP(value);","""if (ch == &lamp || ch == &remoteLock) {
                if (cJSON_GetObjectItem(j_ch, "ev")) return HAPStatus_InvalidValue;
                return static_cast<HAPStatus>(og_aux_write(ch == &remoteLock, value));
            }
            h_value = HOMEKIT_BOOL_CPP(value);""")


    # The ESP8266 server can return a queued client whose peer already closed.
    # status() handles a missing TCP control block, but keepAlive() requires one.
    replace_once(hap, "wifiClient = new WiFiClient(server->wifi_server->available());",
                 """wifiClient = new WiFiClient(server->wifi_server->available());
        if (!wifiClient || wifiClient->status() != ESTABLISHED) {
            delete wifiClient;
            return NULL;
        }""")

    # A response and its event serializer can both retain the client until
    # control returns to the main loop. Only that loop may free the client.
    replace_once(hap, "\t\tcontext->disconnect = true;\n\t\thomekit_server_close_client(context->server, context);",
                      "\t\tcontext->disconnect = true; // defer cleanup after short write")
    replace_once(hap, "\t\t\tcontext->disconnect = true;\n\t\t\thomekit_server_close_client(context->server, context);",
                      "\t\t\tcontext->disconnect = true; // defer cleanup after disconnect")
    replace_once(hap, "\t\thomekit_client_process(context);", """        client_context_t *next = context->next;
        if (!context->disconnect) homekit_client_process(context);
        if (context->disconnect) homekit_server_close_client(server, context);""")
    replace_once(hap, "\t\tcontext = context->next;\n\t}\n\thomekit_server_process_notifications(server);",
                      "\t\tcontext = next;\n\t}\n\thomekit_server_process_notifications(server);")
    replace_once(hap, "if (context->step != HOMEKIT_CLIENT_STEP_PAIR_VERIFY_2OF2) {",
                      "if (context->disconnect || context->step != HOMEKIT_CLIENT_STEP_PAIR_VERIFY_2OF2) {")
    replace_once(hap, "if ((!context) || (!context->socket) || (!context->socket->connected())) {",
                      """if (!context || context->disconnect) return;
    if (!context->socket || !context->socket->connected()) {
        context->disconnect = true;""")

    # Keep the newest value per characteristic. Queued pointers own both
    # the event and its copied HAP value until delivery, eviction or teardown.
    replace_once(hap, "#define HOMEKIT_EVENT_QUEUE_SIZE 4 //original is 20",
                 "#define HOMEKIT_EVENT_QUEUE_SIZE 8")
    replace_once(hap, "malloc(sizeof(client_context_t));\n\tc->server",
                 "calloc(1, sizeof(client_context_t));\n\tif (!c) return NULL;\n\tc->server")
    replace_once(hap, """c->event_queue = (Queue_t*) malloc(sizeof(Queue_t));
	q_init(c->event_queue, sizeof(characteristic_event_t*),
	HOMEKIT_EVENT_QUEUE_SIZE, LIFO, true);""", """c->event_queue = (Queue_t*) calloc(1, sizeof(Queue_t));
	if (!c->event_queue || !q_init(c->event_queue, sizeof(characteristic_event_t*),
	                               HOMEKIT_EVENT_QUEUE_SIZE, FIFO, false)) {
		free(c->event_queue);
		free(c);
		return NULL;
	}""")
    replace_once(hap, "client_context_new(wifiClient);\n\tcontext->server", """client_context_new(wifiClient);
	if (!context) {
		wifiClient->stop();
		delete wifiClient;
		return NULL;
	}
	context->server""")
    replace_once(hap, "void client_context_free(client_context_t *c) {", """static void free_queued_event(characteristic_event_t *event) {
	homekit_value_destruct(&event->value);
	free(event);
}

void client_context_free(client_context_t *c) {""")
    replace_once(hap, "q_clean(c->event_queue);", """characteristic_event_t *event;
		while (q_pop(c->event_queue, &event)) free_queued_event(event);""")
    replace_once(hap, """characteristic_event_t *event = (characteristic_event_t*) malloc(
			sizeof(characteristic_event_t));
	event->characteristic = ch;""", """characteristic_event_t *event;
	for (uint16_t i = 0; i < q_getCount(client->event_queue); ++i) {
		if (q_peekIdx(client->event_queue, &event, i) && event->characteristic == ch) {
			homekit_value_destruct(&event->value);
			homekit_value_copy(&event->value, &value);
			return;
		}
	}
	if (q_isFull(client->event_queue) && q_pop(client->event_queue, &event))
		free_queued_event(event);
	event = (characteristic_event_t*) malloc(sizeof(*event));
	if (!event) { client->disconnect = true; return; }
	event->characteristic = ch;""")
    replace_once(hap, "\n\tq_push(client->event_queue, &event);",
                 "\n\tif (!q_push(client->event_queue, &event)) free_queued_event(event);")

    # A removing controller must receive its encrypted M2 before it is closed.
    # Other sessions of the removed controller are revoked immediately.
    replace_once(hap, 'CLIENT_INFO(context, "Remove Pairing");',
                 'CLIENT_INFO(context, "Remove Pairing");\n        bool closeAfterReply = false;')
    replace_once(hap, "if (c->pairing_id == pairing.id)\n\t\t\t\t\tc->disconnect = true;",
                 """if (c->pairing_id == pairing.id) {
                    if (c == context) closeAfterReply = true;
                    else c->disconnect = true;
                }""")
    replace_once(hap, "send_tlv_response(context, response);\n\n\t\tbreak;\n\t}\n\tcase TLVMethod_ListPairings:",
                 "send_tlv_response(context, response);\n        if (closeAfterReply) context->disconnect = true;\n\t\tbreak;\n\t}\n\tcase TLVMethod_ListPairings:")

    # A TCP stream has no per-command arrival time. Drop existing encrypted
    # sessions after slow pairing work, before processing their buffered input.
    replace_once(hap, "void homekit_server_on_pair_setup(client_context_t *context, const byte *data, size_t size) {",
                 """static void discard_stalled_sessions(homekit_server_t *server, uint32_t began) {
    if (millis() - began < 2000) return;
    for (auto *client = server->clients; client; client = client->next) {
        if (client->encrypted) client->disconnect = true;
    }
}

void homekit_server_on_pair_setup(client_context_t *context, const byte *data, size_t size) {""")
    replace_once(hap, """homekit_server_on_pair_setup(context, (const byte*) context->body,
					context->body_length);""", """const uint32_t began = millis();
            homekit_server_on_pair_setup(context, (const byte*) context->body, context->body_length);
            discard_stalled_sessions(context->server, began);""")
    replace_once(hap, "\n\t\t\tarduino_homekit_preinit(running_server);",
                 "\n            const uint32_t began = millis();\n            arduino_homekit_preinit(running_server);\n            discard_stalled_sessions(running_server, began);")
