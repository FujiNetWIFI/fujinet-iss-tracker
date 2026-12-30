/** 
 * iss-tracker
 *
 * based on Bill Kendrick's Atari version
 *
 * @author thomas cherryhomes
 * @email thom dot cherryhomes at gmail dot com
 * @license gpl v. 3, see LICENSE.md for details
 */

#include <stdlib.h>
#include <stdbool.h>
#include <smartkeys.h>
#include <string.h>
#include <stdio.h>
#include <video/tms99x8.h>
#include <graphics.h>
#include <fujinet-network.h>
#include "fetch.h"
#include "input.h"
#include "iss_json.h"
#include "constants.h"
#include "fuji_time.h"

/* We fetch 2 x 10 positions (wheretheiss.at takes up to 10 timestamps a
   request) = 20 positions. At 5 minutes, we get 20 * 5 = 100 minutes, or
   approx. 1.5 hrs of future positions (approx. one orbit!) */
#define TRACK_CALLS 2
#define TRACK_PER_CALL 10
#define TRACK_TIMESKIP (5 /* minutes */ * 60 /* seconds per minute */)

char longitude[16];
char latitude[16];

unsigned long timestamp;


const unsigned char xpos[360] = 
  { 0,0,1,2,2,3,4,4,5,6,7,7,8,9,9,10,11,12,12,13,14,14,15,16,17,17,18,19,19,20,21,22,22,23,24,24,25,26,27,27,28,29,29,30,31,32,32,33,34,34,35,36,36,37,38,39,39,40,41,41,42,43,44,44,45,46,46,47,48,49,49,50,51,51,52,53,54,54,55,56,56,57,58,59,59,60,61,61,62,63,64,64,65,66,66,67,68,68,69,70,71,71,72,73,73,74,75,76,76,77,78,78,79,80,81,81,82,83,83,84,85,86,86,87,88,88,89,90,91,91,92,93,93,94,95,96,96,97,98,98,99,100,100,101,102,103,103,104,105,105,106,107,108,108,109,110,110,111,112,113,113,114,115,115,116,117,118,118,119,120,120,121,122,123,123,124,125,125,126,127,128,128,129,130,130,131,132,132,133,134,135,135,136,137,137,138,139,140,140,141,142,142,143,144,145,145,146,147,147,148,149,150,150,151,152,152,153,154,155,155,156,157,157,158,159,160,160,161,162,162,163,164,164,165,166,167,167,168,169,169,170,171,172,172,173,174,174,175,176,177,177,178,179,179,180,181,182,182,183,184,184,185,186,187,187,188,189,189,190,191,192,192,193,194,194,195,196,196,197,198,199,199,200,201,201,202,203,204,204,205,206,206,207,208,209,209,210,211,211,212,213,214,214,215,216,216,217,218,219,219,220,221,221,222,223,224,224,225,226,226,227,228,228,229,230,231,231,232,233,233,234,235,236,236,237,238,238,239,240,241,241,242,243,243,244,245,246,246,247,248,248,249,250,251,251,252,253,253,254,255 };

const unsigned char ypos[360] = 
  { 160,159,159,158,158,157,157,156,156,156,155,155,154,154,153,153,152,152,152,151,151,150,150,149,149,148,148,148,147,147,146,146,145,145,144,144,144,143,143,142,142,141,141,140,140,140,139,139,138,138,137,137,136,136,136,135,135,134,134,133,133,132,132,132,131,131,130,130,129,129,128,128,128,127,127,126,126,125,125,124,124,124,123,123,122,122,121,121,120,120,120,119,119,118,118,117,117,116,116,116,115,115,114,114,113,113,112,112,112,111,111,110,110,109,109,108,108,108,107,107,106,106,105,105,104,104,104,103,103,102,102,101,101,100,100,100,99,99,98,98,97,97,96,96,96,95,95,94,94,93,93,92,92,92,91,91,90,90,89,89,88,88,88,87,87,86,86,85,85,84,84,84,83,83,82,82,81,81,80,80,80,79,79,78,78,77,77,76,76,76,75,75,74,74,73,73,72,72,72,71,71,70,70,69,69,68,68,68,67,67,66,66,65,65,64,64,64,63,63,62,62,61,61,60,60,60,59,59,58,58,57,57,56,56,56,55,55,54,54,53,53,52,52,52,51,51,50,50,49,49,48,48,48,47,47,46,46,45,45,44,44,44,43,43,42,42,41,41,40,40,40,39,39,38,38,37,37,36,36,36,35,35,34,34,33,33,32,32,32,31,31,30,30,29,29,28,28,28,27,27,26,26,25,25,24,24,24,23,23,22,22,21,21,20,20,20,19,19,18,18,17,17,16,16,16,15,15,14,14,13,13,12,12,12,11,11,10,10,9,9,8,8,8,7,7,6,6,5,5,4,4,4,3,3,2,2,1,1,0,0 };


/**
 * @brief copy a coordinate, cut to 4 decimals: -48.743230992801 -> -48.7432
 */
static void copy_coord(char *dst, const char *src)
{
  char *dot;

  strncpy(dst,src,15);
  dst[15]=0;
  dot=strchr(dst,'.');
  if (dot && strlen(dot) > 5)
    dot[5]=0;
}

/**
 * @brief degrees (-180 to 180) as an index into xpos/ypos
 */
static int degrees_to_index(const char *s)
{
  int i = atoi(s)+180;

  if (i < 0)
    i = 0;
  else if (i > 359)
    i = 359;

  return i;
}




static FUJI_TIME last_read_time;

State fetch(void)
{
  static bool first_time = true;
  static FUJI_TIME current_time;
  bool ok_to_read = true;
  bool ok;
  char *result;
  static int  retry = 0;
  
  if (first_time)
  {
    first_time = false;
    io_time(&last_read_time);
    ok_to_read = true;
  } else
  {
    ok_to_read =  (fuji_time_elapsed(&current_time, &last_read_time) > RATE_LIMIT_TIMEOUT);
  }

  // rate limit our fetches
  if (! ok_to_read)
  {
    smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
    smartkeys_status("   WAITING...");
    network_close(ISS_NOW_URL);
    csleep(1000);
    return FETCH;
  }

  smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
  smartkeys_status("   FETCHING DATA.");

  retry++;

  ok = false;
  do
  {
  
    // performing a read, but not necessarily success
    io_time(&last_read_time);
  
    // Are we able to connect?
    ok = json_parse(ISS_NOW_URL);
    if (!ok)
    {
      //smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
      //smartkeys_status("   FAILED json parse...");
      //csleep(500);
      break;
    }

    // Did we get a timestamp?
    result = json_query(ISS_NOW_URL,ISS_TIMESTAMP);
    if (! *result)
    {
      //smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
      //smartkeys_status("   FAILED timestamp...");
      //csleep(500);
      ok = false;
      break;
    }

    timestamp=atol(result);
    // is the timestamp valid?
    if (timestamp == 0)
    {
      //smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
      //smartkeys_status("   FAILED timecheck...");
      //csleep(500);
      ok = false;
      break;
    }

    // try and get the longtitude
    result = json_query(ISS_NOW_URL, ISS_LONGITUDE);
    if (! *result)
    {
      //smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
      //smartkeys_status("   FAILED longitude...");
      //csleep(500);
      ok = false;
      break;
    }
    copy_coord(longitude,result);

    // try and get the latitude
    result = json_query(ISS_NOW_URL, ISS_LATITUDE);
    if (! *result)
    {
      //smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
      //smartkeys_status("   FAILED latitude...");
      //csleep(500);
    
      ok = false;
      continue;
    }
    copy_coord(latitude, json_query(ISS_NOW_URL, ISS_LATITUDE));
    
    // if we got here, we're successful!
    ok = true;

  } while(false);

  network_close(ISS_NOW_URL);

  if (! ok)
  {
    if (retry > ISS_POSITION_RETRY_COUNT)
    {
      retry = 0;
      smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
      smartkeys_status("   COULD NOT FETCH DATA.\n   TRYING AGAIN.");
      csleep(500);
    }

    return FETCH;
  } 

  retry = 0;

  return DISPLAY;
}

unsigned char fetch_latitude_to_y(void)
{
  return ypos[degrees_to_index(latitude)];
}

unsigned char fetch_longitude_to_x(void)
{
  return xpos[degrees_to_index(longitude)];
}

/**
 * @brief plot one track fix from the parsed positions in url
 */
static void plot_fix(const char *url, const char *lat_path, const char *lon_path)
{
  unsigned char tx,ty;
  char *result;
  int retry = 0;
  do
  {
    retry++;
    if (retry > ISS_POSITION_RETRY_COUNT)
      break;

    result = json_query(url,lat_path);
    if (! *result)
      continue;

    ty = ypos[degrees_to_index(result)];

    result = json_query(url,lon_path);
    if (! *result)
      continue;
  
    tx = xpos[degrees_to_index(result)]-24;

    plot(tx,ty);
  } while(false);

}

void fetch_track(void)
{
  char url[MAX_URL];
  char lat_path[16], lon_path[16];
  char *p;
  unsigned char i, j;
  int retry = 0;

  smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
  smartkeys_status("   FETCHING UPCOMING ISS POSITIONS...");

  vdp_color(1,1,4); // using color clash in our favor!

  for (i=0;i<TRACK_CALLS;i++)
  {
      strcpy(url,TRACKING_URL);
      p = url + strlen(url);
      for (j=0;j<TRACK_PER_CALL;j++)
	       p += sprintf(p, j ? ",%ld" : "%ld",
          
		  timestamp + TRACK_TIMESKIP * (i * TRACK_PER_CALL + j));

      io_time(&last_read_time);

      do
      {
        if (json_parse(url))
	        for (j=0;j<TRACK_PER_CALL;j++)
	        {
	          sprintf(lat_path, TRACKING_LATITUDE,   j);
	          sprintf(lon_path, TRACKING_LONGTITUDE, j);
	          plot_fix(url,lat_path,lon_path);
	        }
        else
        {
          if (retry > ISS_POSITION_RETRY_COUNT)
            break;
          else
          {
            network_close(url);
            csleep(TRACKING_DELAY);
            continue;
          }
        }

      } while (false);

      network_close(url);
      csleep(TRACKING_DELAY); // wheretheiss.at allows about one request a second
  }
}

/**
 * @brief wait for SmartKey V or VI
 */
static unsigned char wait_abort_next(void)
{
  unsigned char k;

  do
    k=input();
  while (k != KEY_SMART_V && k != KEY_SMART_VI);

  return k;
}

void fetch_who(void)
{
  char q[30];
  char statusmsg[255];
  char name[30];
  char craft[30];
  char *result;
  int i, n;

  smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
  smartkeys_status("   FETCHING CREW LIST.");

  io_time(&last_read_time);

  if (!json_parse(WHO_IN_SPACE_URL))
  {
    network_close(WHO_IN_SPACE_URL);
    smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
    smartkeys_status("   COULD NOT FETCH CREW LIST.");
    csleep(300);
    return;
  }

  io_time(&last_read_time);
  n = atoi(json_query(WHO_IN_SPACE_URL, WHO_NUMBER));

  for (i=0; i<n; i++)
  {
    sprintf(q,WHO_PERSON, i);

    io_time(&last_read_time);
    result = json_query(WHO_IN_SPACE_URL,q);
    if (! *result)
	    break;

    strncpy(name,  result, sizeof(name));
    sanitize(name, sizeof(name));

    sprintf(q,WHO_CRAFT, i);

    io_time(&last_read_time);
    result = json_query(WHO_IN_SPACE_URL,q);
    if (! *result)
	    break;

    strncpy(craft, result, sizeof(craft));
    sanitize(craft, sizeof(craft));

    sprintf(statusmsg,"   ASTRONAUT: #%d/%d\n %s\n     is on %s",i+1, n, name, craft);
    smartkeys_display(NULL,NULL,NULL,NULL," ABORT","  NEXT");
    smartkeys_status(statusmsg);

    if (wait_abort_next() == KEY_SMART_V)
    {
	     break;
    }
  }

  network_close(WHO_IN_SPACE_URL);
}
