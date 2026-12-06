/**
 * @file 
 * @brief Manage shared comms timeouts 
 */

 /** @brief Begin a new receive op */
void startReceiveOperation(void);

 /** @brief Checks whether the current serial command should be timed out 
 * 
 * @return true if the serial command has been waiting too long
*/
bool hasReceiveTimedOut(void);