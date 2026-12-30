/** 
 * iss-tracker
 *
 * based on Bill Kendrick's Atari version
 *
 * @author thomas cherryhomes
 * @email thom dot cherryhomes at gmail dot com
 * @license gpl v. 3, see LICENSE.md for details
 */

#ifndef STATE_H
#define STATE_H

typedef enum _state
  {
    INIT,
    WELCOME,
    FETCH,
    DISPLAY,
    TRACK,
    WHO,
    DO_NOTHING
  } State;

#endif /* STATE_H */
