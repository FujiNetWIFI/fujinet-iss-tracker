/** 
 * iss-tracker
 *
 * based on Bill Kendrick's Atari version
 *
 * @author thomas cherryhomes
 * @email thom dot cherryhomes at gmail dot com
 * @license gpl v. 3, see LICENSE.md for details
 */

#ifndef CONSTANTS_H
#define CONSTANTS_H

// Displayed at startup
#define CLIENT_VERSION "v1.7.1-" GIT_REVISION

// don't make json fetches more frequently than this in seconds
#define RATE_LIMIT_TIMEOUT      (2)

// How long to display the version number on startup in milliseconds
#define WELCOME_DELAY           (1000)

// How Frequency, in seconds, to update the tracking information
#define LOCATION_TIME_FREQUENCY (10*60)

// maximum json URL
#define MAX_URL (256)

#endif