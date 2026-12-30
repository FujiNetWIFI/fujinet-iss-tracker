#include "iss_json.h"
#include <fujinet-network.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

char json_data[1025];
char json_query_str[256];
char tmp[256];

/**
 * @brief open url as an HTTP GET and have the FujiNet parse it as JSON
 * @return true if both worked; the caller closes url either way
 */
bool json_parse(const char *url)
{
  FN_ERR ret;
  char temp[100];
  int retry = 0;
  
  do 
  {
    retry++;

    ret = network_open(url,OPEN_MODE_HTTP_GET,OPEN_TRANS_NONE);
    if (ret != FN_ERR_OK)
    {
      if (retry < 3)
      {
        network_close(url);
        csleep(100);
        continue;
      } 
      
      //sprintf(temp, "%s\nnetwork open returned %d", url, ret);
      //smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
      //smartkeys_status(temp);
      //csleep(500);
      break;
      
    } else
      csleep(100);

    ret = network_json_parse(url);
    if (ret != FN_ERR_OK)
    {
      if (retry < 3)
      {
        network_close(url);
        csleep(100);
        continue;  // try again from the top
      }

      //sprintf(temp, "network json parse returned %d", ret);
      //smartkeys_display(NULL,NULL,NULL,NULL,NULL,NULL);
      //smartkeys_status(temp);
      //csleep(500);
      break;
    }
      
    break;

  } while (true);
  return  ret == FN_ERR_OK;
}

/**
 * @brief query path in the parsed JSON of url
 * @return pointholding the value, or NULL if there is none
 *
 * FujiNet sends nothing for an empty result, so a read of one waits out
 * all its retries: 100 s under adamcore (FujiNet Go Adam). Set the query
 * and read only if STATUS has bytes waiting. That covers a missing key, an
 * HTTP error page and a failed parse, which adamcore can't flag.
 */
char *json_query(const char *url, const char *path)
{
  uint16_t bw;
  uint8_t c, err;
  char *result;

  json_data[0]=0;
  result = json_data;

  if (NETCALL_D(NETCMD_QUERY,network_unit(url),path,strlen(path)))
  {
    if (network_status(url,&bw,&c,&err) == FN_ERR_OK && bw)
      network_json_query(url,path,json_data);
  }
  return result;
}

void sanitize(char *element, int size)
{
  int i;
  element[size-1] = '\0';
  for(i=0; i<size; i++)
  {
    if (element[i] == 13 || element[i] == 10)
      element[i] = '\0';
  }
}

