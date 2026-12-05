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

/* open-notify's position is stale and its crew list is from 2024, so the
   position and track come from wheretheiss.at and the crew from corquaid. */
#define URL "N:HTTPS://api.wheretheiss.at/v1/satellites/25544"
#define TRACKING_URL "N:HTTPS://api.wheretheiss.at/v1/satellites/25544/positions?timestamps="
#define WHO_URL "N:HTTPS://corquaid.github.io/international-space-station-APIs/JSON/people-in-space.json"
/* We fetch 2 x 10 positions (wheretheiss.at takes up to 10 timestamps a
   request) = 20 positions. At 5 minutes, we get 20 * 5 = 100 minutes, or
   approx. 1.5 hrs of future positions (approx. one orbit!) */
#define TRACK_CALLS 2
#define TRACK_PER_CALL 10
#define TRACK_TIMESKIP (5 /* minutes */ * 60 /* seconds per minute */)

char longitude[16];
char latitude[16];

unsigned long timestamp;

/* An AdamNet read is a whole packet, up to 1024 bytes, and the query
   NUL-terminates after it. */
static char qbuf[1025];

const unsigned char xpos[360] = 
  { 0,0,1,2,2,3,4,4,5,6,7,7,8,9,9,10,11,12,12,13,14,14,15,16,17,17,18,19,19,20,21,22,22,23,24,24,25,26,27,27,28,29,29,30,31,32,32,33,34,34,35,36,36,37,38,39,39,40,41,41,42,43,44,44,45,46,46,47,48,49,49,50,51,51,52,53,54,54,55,56,56,57,58,59,59,60,61,61,62,63,64,64,65,66,66,67,68,68,69,70,71,71,72,73,73,74,75,76,76,77,78,78,79,80,81,81,82,83,83,84,85,86,86,87,88,88,89,90,91,91,92,93,93,94,95,96,96,97,98,98,99,100,100,101,102,103,103,104,105,105,106,107,108,108,109,110,110,111,112,113,113,114,115,115,116,117,118,118,119,120,120,121,122,123,123,124,125,125,126,127,128,128,129,130,130,131,132,132,133,134,135,135,136,137,137,138,139,140,140,141,142,142,143,144,145,145,146,147,147,148,149,150,150,151,152,152,153,154,155,155,156,157,157,158,159,160,160,161,162,162,163,164,164,165,166,167,167,168,169,169,170,171,172,172,173,174,174,175,176,177,177,178,179,179,180,181,182,182,183,184,184,185,186,187,187,188,189,189,190,191,192,192,193,194,194,195,196,196,197,198,199,199,200,201,201,202,203,204,204,205,206,206,207,208,209,209,210,211,211,212,213,214,214,215,216,216,217,218,219,219,220,221,221,222,223,224,224,225,226,226,227,228,228,229,230,231,231,232,233,233,234,235,236,236,237,238,238,239,240,241,241,242,243,243,244,245,246,246,247,248,248,249,250,251,251,252,253,253,254,255 };

const unsigned char ypos[360] = 
  { 160,159,159,158,158,157,157,156,156,156,155,155,154,154,153,153,152,152,152,151,151,150,150,149,149,148,148,148,147,147,146,146,145,145,144,144,144,143,143,142,142,141,141,140,140,140,139,139,138,138,137,137,136,136,136,135,135,134,134,133,133,132,132,132,131,131,130,130,129,129,128,128,128,127,127,126,126,125,125,124,124,124,123,123,122,122,121,121,120,120,120,119,119,118,118,117,117,116,116,116,115,115,114,114,113,113,112,112,112,111,111,110,110,109,109,108,108,108,107,107,106,106,105,105,104,104,104,103,103,102,102,101,101,100,100,100,99,99,98,98,97,97,96,96,96,95,95,94,94,93,93,92,92,92,91,91,90,90,89,89,88,88,88,87,87,86,86,85,85,84,84,84,83,83,82,82,81,81,80,80,80,79,79,78,78,77,77,76,76,76,75,75,74,74,73,73,72,72,72,71,71,70,70,69,69,68,68,68,67,67,66,66,65,65,64,64,64,63,63,62,62,61,61,60,60,60,59,59,58,58,57,57,56,56,56,55,55,54,54,53,53,52,52,52,51,51,50,50,49,49,48,48,48,47,47,46,46,45,45,44,44,44,43,43,42,42,41,41,40,40,40,39,39,38,38,37,37,36,36,36,35,35,34,34,33,33,32,32,32,31,31,30,30,29,29,28,28,28,27,27,26,26,25,25,24,24,24,23,23,22,22,21,21,20,20,20,19,19,18,18,17,17,16,16,16,15,15,14,14,13,13,12,12,12,11,11,10,10,9,9,8,8,8,7,7,6,6,5,5,4,4,4,3,3,2,2,1,1,0,0 };


/**
 * @brief open url as an HTTP GET and have the FujiNet parse it as JSON
 * @return true if both worked; the caller closes url either way
 */
static bool open_parse(const char *url)
{
  if (network_open(url,OPEN_MODE_HTTP_GET,OPEN_TRANS_NONE) != FN_ERR_OK)
    return false;

  return network_json_parse(url) == FN_ERR_OK;
}

/**
 * @brief query path in the parsed JSON of url
 * @return qbuf, holding the value, or empty if there is none
 *
 * FujiNet sends nothing for an empty result, so a read of one waits out
 * all its retries: 100 s under adamcore (FujiNet Go Adam). Set the query
 * and read only if STATUS has bytes waiting. That covers a missing key, an
 * HTTP error page and a failed parse, which adamcore can't flag.
 */
static const char *query(const char *url, const char *path)
{
  uint16_t bw;
  uint8_t c, err;

  qbuf[0]=0;

  if (!NETCALL_D(NETCMD_QUERY,network_unit(url),path,strlen(path)))
    return qbuf;

  if (network_status(url,&bw,&c,&err) == FN_ERR_OK && bw)
    network_json_query(url,path,qbuf);

  return qbuf;
}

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

State fetch(void)
{
  bool ok;

  smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
  smartkeys_status("   FETCHING DATA.");

  ok = open_parse(URL) && *query(URL,"/timestamp");
  if (ok)
    {
      timestamp=atol(qbuf);
      copy_coord(longitude,query(URL,"/longitude"));
      copy_coord(latitude,query(URL,"/latitude"));
    }

  network_close(URL);

  if (!ok)
    {
      smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
      smartkeys_status("   COULD NOT FETCH DATA.\n   TRYING AGAIN.");
      csleep(500);

      // With no fix yet there is nothing to show, so try again.
      if (!timestamp)
        return FETCH;
    }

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

  if (!*query(url,lat_path))
    return;
  ty = ypos[degrees_to_index(qbuf)];

  if (!*query(url,lon_path))
    return;
  tx = xpos[degrees_to_index(qbuf)]-24;

  plot(tx,ty);
}

void fetch_track(void)
{
  char url[192];
  char lat_path[16], lon_path[16];
  char *p;
  unsigned char i, j;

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

      if (open_parse(url))
	for (j=0;j<TRACK_PER_CALL;j++)
	  {
	    sprintf(lat_path,"/%d/latitude",j);
	    sprintf(lon_path,"/%d/longitude",j);
	    plot_fix(url,lat_path,lon_path);
	  }

      network_close(url);
      csleep(100); // wheretheiss.at allows about one request a second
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
  char q[20];
  char statusmsg[96];
  int i, n;

  smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
  smartkeys_status("   FETCHING CREW LIST.");

  if (!open_parse(WHO_URL))
    {
      network_close(WHO_URL);
      smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
      smartkeys_status("   COULD NOT FETCH CREW LIST.");
      csleep(300);
      return;
    }

  n = atoi(query(WHO_URL,"/number"));

  for (i=0;i<n;i++)
    {
      sprintf(q,"/people/%d/name",i);
      if (!*query(WHO_URL,q))
	break;

      qbuf[63]=0;
      sprintf(statusmsg,"   ASTRONAUT: %s",qbuf);
      smartkeys_display(NULL,NULL,NULL,NULL," ABORT","  NEXT");
      smartkeys_status(statusmsg);

      if (wait_abort_next() == KEY_SMART_V)
	break;
    }

  network_close(WHO_URL);
}
