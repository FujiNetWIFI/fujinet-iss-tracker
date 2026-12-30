#include <fujinet-network.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>



/***** ISS POSITION ****************************************************************** */

#define ISS_NOW_WHEREIS_URL     "N:HTTPS://api.wheretheiss.at/v1/satellites/25544"
#define ISS_LATITUDE_WHEREIS    "/latitude"
#define ISS_LONGITUDE_WHEREIS   "/longitude"
#define ISS_TIMESTAMP_WHEREIS   "/timestamp"
    /*
    {
    "name":"iss",
    "id":25544,
    "latitude":-18.018266683011,
    "longitude":171.42741022058,
    "altitude":418.5357661577,
    "velocity":27583.474188087,
    "visibility":"daylight",
    "footprint":4500.0065816163,
    "timestamp":1797903117,
    "daynum":2461396.5638542,
    "solar_lat":-23.437687295582,
    "solar_lon":156.59581439649,
    "units":"kilometers"
    }
    */

#define ISS_NOW_OPEN_NOTIFY_URL  "http://api.open-notify.org/iss-now.json"
    /*
    {
    "iss_position": {
            "latitude": "-9.6967", 
            "longitude": "13.3043"}, 
        "message": "success", 
        "timestamp": 1798571901
    }
    */
#define ISS_LATITUDE_OPEN_NOTIFY     "/iss_position/latitude"
#define ISS_LONGITUDE_OPEN_NOTIFY    "/iss_position/longitude"
#define ISS_TIMESTAMP_OPEN_NOTIFY    "/timestamp"


/******* ISS TRACKING **************************************************************** */


#define TRACKING_WHEREIS_URL        "N:HTTPS://api.wheretheiss.at/v1/satellites/25544/positions?timestamps="
#define TRACKING_LATITUDE_WHEREIS   "/%d/latitude"
#define TRACKING_LONGTITUDE_WHEREIS "/%d/longitude"
#define TRACKING_DELAY_WHEREIS      (100)
    /*
    [
        {
        "name":"iss",
        "id":25544,
        "latitude":7.1968908529967,
        "longitude":60.044011550192,
        "altitude":420.71351882199,
        "velocity":27571.98562669,
        "visibility":"daylight",
        "footprint":4511.0917440604,
        "timestamp":1653813276,
        "daynum":2459728.8573611,
        "solar_lat":21.638079352284,
        "solar_lon":50.704597397843,
        "units":"kilometers"
        },
        ...
    */




/* WHO IN SPACE*/

#define WHO_IN_SPACE_URL "N:https://corquaid.github.io/international-space-station-APIs/JSON/people-in-space.json"
#define WHO_NUMBER       "/number"
#define WHO_PERSON       "/people/%d/name"
#define WHO_CRAFT        "/people/%d/spacecraft"
    /*
    {
    "number": 10,
    "iss_expedition": 75,
    "expedition_patch": "https://upload.wikimedia.org/wikipedia/commons/3/3d/ISS_Expedition_75_Patch.png",
    "expedition_url": "https://en.wikipedia.org/wiki/Expedition_75",
    "expedition_image": "https://upload.wikimedia.org/wikipedia/commons/4/44/The_official_portrait_of_the_Expedition_75_crew_%28iss075-s-002%29.jpg",
    "expedition_start_date": 1785016800,
    "people": [
        {
        "id": 1,
        "name": "Zhu Yangzhu",
        "country": "China",
        "flag_code": "cn",
        "agency": "CMSA",
        "position": "Commander",
        "spacecraft": "Shenzhou 23",
        "launched": 1779628116,
        "iss": false,
        "days_in_space": 150,
        "url": "https://en.wikipedia.org/wiki/Zhu_Yangzhu",
        "image": "https://upload.wikimedia.org/wikipedia/commons/9/97/Zhu_Yangzhu_%2820260523%29.jpg",
        "instagram": "",
        "twitter": "",
        "facebook": ""
        },
        {
        "id": 2,
        "name": "Pyotr Dubrov",
        "country": "Russia",
        "flag_code": "ru",
        "agency": "Roscosmos",
        "position": "Commander",
        "spacecraft": "Soyuz MS-29",
        "launched": 1784040463,
        "iss": true,
        "days_in_space": 355,
        "url": "https://en.wikipedia.org/wiki/Pyotr_Dubrov",
        "image": "https://upload.wikimedia.org/wikipedia/commons/d/d9/Pyotr_Dubrov_in_2021.jpg",
        "instagram": "https://www.instagram.com/petr.v.dubrov/",
        "twitter": "",
        "facebook": "https://www.facebook.com/p.v.dubrov"
        },
        ...
    */


#define ISS_NOW_URL             ISS_NOW_OPEN_NOTIFY_URL
#define ISS_LATITUDE            ISS_LATITUDE_OPEN_NOTIFY
#define ISS_LONGITUDE           ISS_LONGITUDE_OPEN_NOTIFY
#define ISS_TIMESTAMP           ISS_TIMESTAMP_OPEN_NOTIFY

#define TRACKING_URL            TRACKING_WHEREIS_URL
#define TRACKING_LATITUDE       TRACKING_LATITUDE_WHEREIS
#define TRACKING_LONGTITUDE     TRACKING_LONGTITUDE_WHEREIS
#define TRACKING_DELAY          TRACKING_DELAY_WHEREIS


bool json_parse(const char *url);
char *json_query(const char *url, const char *path);
void sanitize(char *element, int size);