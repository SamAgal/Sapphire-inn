#include "mongoose.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define TOTAL_ROOMS 100

struct Room {
    int id;
    int hotel_id;
    char type[30];
    int available;
    int price;
};

struct Hotel {
    int id;
    char name[50];
    char review1[200];
    char review2[200];
};

struct Room db_rooms[TOTAL_ROOMS];
struct Hotel db_hotels[2];

void init_database() {
    // Initialize Hotel Metadata and Text Reviews
    db_hotels[0] = (struct Hotel){1, "The Sapphire Inn (Chennai)", 
        "Absolutely wonderful stay. The staff was incredibly polite, but the WiFi in the lobby needs a bit of improvement.", 
        "A very comfortable inn right in the city center. The amenities were top notch and the rooms were spotless."};
    
    db_hotels[1] = (struct Hotel){2, "The Sapphire Crest (Ooty)", 
        "Breathtaking views from the mountain! The fireplace in the suite was perfect. Highly recommend for a getaway.", 
        "Good food and great service, though the parking area was a bit congested. Overall, a fantastic experience."};

    // Initialize 100 Rooms (5 Floors per hotel, 10 rooms per floor, MIXED TYPES)
    int room_idx = 0;
    for (int h = 1; h <= 2; h++) {
        for (int floor = 1; floor <= 5; floor++) {
            for (int r = 1; r <= 10; r++) {
                int room_num = (floor * 100) + r;
                char type[30];
                int price;

                // Mix the room types across all floors
                if (r % 10 == 1 || r % 10 == 9) {
                    strcpy(type, "Executive Suite"); price = (h == 1) ? 14000 : 16500;
                } else if (r % 2 == 0) {
                    strcpy(type, "Deluxe Double"); price = (h == 1) ? 6500 : 7800;
                } else {
                    strcpy(type, "Standard Comfort"); price = (h == 1) ? 3500 : 4200;
                }

                db_rooms[room_idx] = (struct Room){room_num, h, "", 1, price};
                strcpy(db_rooms[room_idx].type, type);
                room_idx++;
            }
        }
    }

    // PRE-BOOKING LOGIC: Blacking out random rooms across floors to simulate a live hotel
    db_rooms[3].available = 0;  // 104 Chennai
    db_rooms[14].available = 0; // 205 Chennai
    db_rooms[28].available = 0; // 309 Chennai
    db_rooms[41].available = 0; // 502 Chennai
    db_rooms[55].available = 0; // 106 Ooty
    db_rooms[72].available = 0; // 303 Ooty
    db_rooms[98].available = 0; // 509 Ooty
}

// LOG FILE DISPATCH (Simulating Email / SMS via C File Handling)
void dispatch_communications(const char* name, const char* email, const char* phone, int room_id, int hotel_id) {
    FILE *log = fopen("communications_dispatch.log", "a+");
    if (log) {
        time_t t = time(NULL);
        struct tm tm = *localtime(&t);
        fprintf(log, "====================================================\n");
        fprintf(log, "TIMESTAMP: %d-%02d-%02d %02d:%02d:%02d\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
        fprintf(log, "STATUS: RESERVATION SECURED\n");
        fprintf(log, "GUEST: %s\n", name);
        fprintf(log, "--> [EMAIL DISPATCHED] TO: %s \n", email);
        fprintf(log, "--> [SMS DISPATCHED] TO: %s \n", phone);
        fprintf(log, "ASSET RESERVED: Room %d at Property %d\n", room_id, hotel_id);
        fprintf(log, "====================================================\n\n");
        fclose(log);
    }
}

static void handle_api_request(struct mg_connection *c, struct mg_http_message *hm) {
    
    // 1. CRITICAL WEB SECURITY FIX: Handle CORS Preflight 'OPTIONS' Handshake
    if (mg_match(hm->method, mg_str("OPTIONS"), NULL)) {
        mg_http_reply(c, 204, 
            "Access-Control-Allow-Origin: *\r\n"
            "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
            "Access-Control-Allow-Headers: Content-Type\r\n", "");
        return;
    }

    // 2. ROUTE: Get Hotel Info & Reviews
    if (mg_match(hm->uri, mg_str("/api/hotels"), NULL)) {
        char json[2048];
        snprintf(json, sizeof(json), 
            "[{\"id\":1, \"name\":\"%s\", \"r1\":\"%s\", \"r2\":\"%s\"}, "
            "{\"id\":2, \"name\":\"%s\", \"r1\":\"%s\", \"r2\":\"%s\"}]",
            db_hotels[0].name, db_hotels[0].review1, db_hotels[0].review2,
            db_hotels[1].name, db_hotels[1].review1, db_hotels[1].review2);
        
        mg_http_reply(c, 200, "Content-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n", "%s", json);
    } 
    
    // 3. ROUTE: Get Rooms Filtered by Location
    else if (mg_match(hm->uri, mg_str("/api/rooms"), NULL)) {
        double query_hotel_id = 1;
        mg_json_get_num(hm->body, "$.hotel_id", &query_hotel_id);
        int target_hotel = (int)query_hotel_id;

        char *json = malloc(32768); // Allocation safety margin for entire dataset
        strcpy(json, "[");
        int first = 1;

        for (int i = 0; i < TOTAL_ROOMS; i++) {
            if (db_rooms[i].hotel_id == target_hotel) {
                char buffer[200];
                snprintf(buffer, sizeof(buffer), "%s{\"id\":%d, \"type\":\"%s\", \"price\":%d, \"available\":%d}", 
                         (first ? "" : ","), db_rooms[i].id, db_rooms[i].type, db_rooms[i].price, db_rooms[i].available);
                strcat(json, buffer);
                first = 0;
            }
        }
        strcat(json, "]");
        mg_http_reply(c, 200, "Content-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n", "%s", json);
        free(json); 
    } 
    
    // 4. ROUTE: Process Booking Identity Fields
    else if (mg_match(hm->uri, mg_str("/api/book"), NULL)) {
        double r_id = 0, h_id = 1;
        char guest[100] = "", email[100] = "", phone[50] = "";
        
        mg_json_get_num(hm->body, "$.hotel_id", &h_id);
        mg_json_get_num(hm->body, "$.room_id", &r_id);
        
        // Mongoose 8.x Compliant Dynamic String Parsing Blocks
        char *g_str = mg_json_get_str(hm->body, "$.guest");
        char *e_str = mg_json_get_str(hm->body, "$.email");
        char *p_str = mg_json_get_str(hm->body, "$.phone");

        if (g_str) { snprintf(guest, sizeof(guest), "%s", g_str); free(g_str); }
        if (e_str) { snprintf(email, sizeof(email), "%s", e_str); free(e_str); }
        if (p_str) { snprintf(phone, sizeof(phone), "%s", p_str); free(p_str); }
        
        int target_hotel = (int)h_id;
        int target_room = (int)r_id;
        int success = 0;

        // Atomic conditional check-and-lock implementation
        for (int i = 0; i < TOTAL_ROOMS; i++) {
            if (db_rooms[i].hotel_id == target_hotel && db_rooms[i].id == target_room && db_rooms[i].available == 1) {
                db_rooms[i].available = 0; 
                success = 1;
                break;
            }
        }

        if (success) {
            dispatch_communications(guest, email, phone, target_room, target_hotel);
            mg_http_reply(c, 200, "Content-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n", "{\"status\":\"Success\"}");
        } else {
            mg_http_reply(c, 400, "Content-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\n", "{\"error\":\"Resource Lock Conflict.\"}");
        }
    } else {
        mg_http_reply(c, 404, "", "API Endpoint Not Found");
    }
}

static void fn(struct mg_connection *c, int ev, void *ev_data) {
    if (ev == MG_EV_HTTP_MSG) {
        struct mg_http_message *hm = (struct mg_http_message *) ev_data;
        if (mg_match(hm->uri, mg_str("/api/*"), NULL)) {
            handle_api_request(c, hm);
        } else {
            struct mg_http_serve_opts opts = {.root_dir = "./frontend"};
            mg_http_serve_dir(c, ev_data, &opts);
        }
    }
}

int main(void) {
    init_database(); 
    struct mg_mgr mgr;
    mg_mgr_init(&mgr);
    mg_http_listen(&mgr, "http://0.0.0.0:8000", fn, NULL);
    printf("[SYS] The Sapphire Inn Engine online. CORS parameters active. Port 8000.\n");
    for (;;) mg_mgr_poll(&mgr, 1000);
    mg_mgr_free(&mgr);
    return 0;
}
