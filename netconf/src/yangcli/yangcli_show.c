/*
 * Copyright (c) 2008 - 2012, Andy Bierman, All Rights Reserved.
 * 
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 * KIND, either express or implied.  See the License for the
 * specific language governing permissions and limitations
 * under the License.    
 */
/*  FILE: yangcli_show.c

   NETCONF YANG-based CLI Tool

   show command

*********************************************************************
*                                                                   *
*                  C H A N G E   H I S T O R Y                      *
*                                                                   *
*********************************************************************

date         init     comment
----------------------------------------------------------------------
13-aug-09    abb      begun; moved from yangcli_cmd.c

*********************************************************************
*                                                                   *
*                     I N C L U D E    F I L E S                    *
*                                                                   *
*********************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <libssh2.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <ctype.h>

#include "libtecla.h"

#include "procdefs.h"
#include "log.h"
#include "mgr.h"
#include "mgr_ses.h"
#include "ncx.h"
#include "ncxconst.h"
#include "ncxmod.h"
#include "obj.h"
#include "obj_help.h"
#include "runstack.h"
#include "status.h"
#include "typ.h"
#include "val.h"
#include "val_util.h"
#include "var.h"
#include "xmlns.h"
#include "xml_util.h"
#include "xml_val.h"
#include "xml_wr.h"
#include "yangconst.h"
#include "yangcli.h"
#include "yangcli_cmd.h"
#include "yangcli_show.h"
#include "yangcli_util.h"


/********************************************************************
 * FUNCTION show_user_var
 * 
 * generate the output for a global or local variable
 *
 * INPUTS:
 *   server_cb == server control block to use
 *   varname == variable name to show
 *   vartype == type of user variable
 *   val == value associated with this variable
 *   mode == help mode in use
 *
 * RETURNS:
 *   status
 *********************************************************************/
static status_t
    show_user_var (server_cb_t *server_cb,
                   const xmlChar *varname,
                   var_type_t vartype,
                   val_value_t *val,
                   help_mode_t mode)
{
    xmlChar      *objbuff;
    logfn_t       logfn;
    boolean       imode;
    int32         doubleindent;
    status_t      res;

    res = NO_ERR;
    doubleindent = 1;

    imode = interactive_mode();
    if (imode) {
        logfn = log_stdout;
    } else {
        logfn = log_write;
    }

    switch (vartype) {
    case VAR_TYP_GLOBAL:
    case VAR_TYP_LOCAL:
    case VAR_TYP_SESSION:
    case VAR_TYP_SYSTEM:
    case VAR_TYP_CONFIG:
        if (xml_strcmp(varname, val->name)) {
            doubleindent = 2;

            (*logfn)("\n   %s ", varname);

            if (val->obj && obj_is_data_db(val->obj)) {
                res = obj_gen_object_id(val->obj, &objbuff);
                if (res != NO_ERR) {
                    (*logfn)("[no object id]\n   ");
                } else {
                    (*logfn)("[%s]\n   ", objbuff);
                    m__free(objbuff);
                }
            }
        } else if (server_cb->display_mode == NCX_DISPLAY_MODE_JSON) {
            (*logfn)("\n   %s: ", varname);
            if (!typ_is_simple(val->btyp)) {
                (*logfn)("\n");
            }
        }
        break;
    default:
        ;
    }

    if (!typ_is_simple(val->btyp) && mode == HELP_MODE_BRIEF) {
        if (doubleindent == 1) {
            (*logfn)("\n   %s (%s)",
                     varname,
                     tk_get_btype_sym(val->btyp));
        } else {
            (*logfn)("\n      (%s)", 
                     tk_get_btype_sym(val->btyp));
        }
    } else {
        val_dump_value_max(val, 
                           server_cb->defindent * doubleindent,
                           server_cb->defindent,
                           (imode) ? DUMP_VAL_STDOUT : DUMP_VAL_LOG,
                           server_cb->display_mode,
                           FALSE,
                           FALSE);
    }

    return res;

}  /* show_user_var */


/********************************************************************
 * FUNCTION do_show_cli (sub-mode of local RPC)
 * 
 * show CLI parms
 *
 * INPUTS:
 *  server_cb == server control block to use
 *********************************************************************/
static void
    do_show_cli (server_cb_t *server_cb)
{
    val_value_t  *mgrset;
    logfn_t       logfn;
    boolean       imode;

    imode = interactive_mode();
    if (imode) {
        logfn = log_stdout;
    } else {
        logfn = log_write;
    }

    mgrset = get_mgr_cli_valset();

    /* CLI Parameters */
    if (mgrset && val_child_cnt(mgrset)) {
        (*logfn)("\nCLI Variables\n");
        val_dump_value_max(mgrset, 
                           0,
                           server_cb->defindent,
                           (imode) ? DUMP_VAL_STDOUT : DUMP_VAL_LOG,
                           server_cb->display_mode,
                           FALSE,
                           FALSE);
        (*logfn)("\n");
    } else {
        (*logfn)("\nNo CLI variables\n");
    }

}  /* do_show_cli */


/********************************************************************
 * FUNCTION do_show_session (sub-mode of local RPC)
 * 
 * show session startup screen
 *
 * INPUTS:
 *  server_cb == server control block to use
 *  mode == help mode
 *********************************************************************/
static void
    do_show_session (server_cb_t *server_cb,
                     help_mode_t mode)
{
    ses_cb_t     *scb;

    scb = mgr_ses_get_scb(server_cb->mysid);
    if (scb == NULL) {
        /* session was dropped */
        log_write("\nError: No session available."
                  " Not connected to any server.\n");
        return;
    }

    report_capabilities(server_cb, scb, FALSE, mode);
    log_write("\n");

}  /* do_show_session */


/********************************************************************
 * FUNCTION do_show_system (sub-mode of local RPC)
 * 
 * show system parms
 *
 * INPUTS:
 *  server_cb == server control block to use
 *  mode == help mode
 *********************************************************************/
static void
    do_show_system (server_cb_t *server_cb,
                    help_mode_t mode)
{
    ncx_var_t    *var;
    dlq_hdr_t    *que;
    logfn_t       logfn;
    boolean       imode, first;

    imode = interactive_mode();
    if (imode) {
        logfn = log_stdout;
    } else {
        logfn = log_write;
    }

    /* System Script Variables */
    que = runstack_get_que(server_cb->runstack_context, ISGLOBAL);
    first = TRUE;
    for (var = (ncx_var_t *)dlq_firstEntry(que);
         var != NULL;
         var = (ncx_var_t *)dlq_nextEntry(var)) {
        
        if (var->vartype != VAR_TYP_SYSTEM) {
            continue;
        }

        if (first) {
            (*logfn)("\nRead-only environment variables\n");
            first = FALSE;
        }
        show_user_var(server_cb,
                      var->name, 
                      var->vartype,
                      var->val,
                      mode);
    }
    if (first) {
        (*logfn)("\nNo read-only environment variables\n");
    }
    (*logfn)("\n");

    /* System Config Variables */
    que = runstack_get_que(server_cb->runstack_context, ISGLOBAL);
    first = TRUE;
    for (var = (ncx_var_t *)dlq_firstEntry(que);
         var != NULL;
         var = (ncx_var_t *)dlq_nextEntry(var)) {

        if (var->vartype != VAR_TYP_CONFIG) {
            continue;
        }

        if (first) {
            (*logfn)("\nRead-write system variables\n");
            first = FALSE;
        }
        show_user_var(server_cb,
                      var->name,
                      var->vartype,
                      var->val,
                      mode);
    }
    if (first) {
        (*logfn)("\nNo system config variables\n");
    }
    (*logfn)("\n");

}  /* do_show_system */


/********************************************************************
 * FUNCTION do_show_vars (sub-mode of local RPC)
 * 
 * show brief info for all user variables
 *
 * INPUTS:
 *  server_cb == server control block to use
 *  mode == help mode requested
 *  shortmode == TRUE if printing just global or local variables
 *               FALSE to print everything
 *  isglobal == TRUE if print just globals
 *              FALSE to print just locals
 *              Ignored unless shortmode==TRUE
 * isany == TRUE to choose global or local
 *          FALSE to use 'isglobal' valuse only
 * RETURNS:
 *   status
 *********************************************************************/
static status_t
    do_show_vars (server_cb_t *server_cb,
                  help_mode_t mode,
                  boolean shortmode,
                  boolean isglobal,
                  boolean isany)

{
    ncx_var_t    *var;
    dlq_hdr_t    *que;
    logfn_t       logfn;
    boolean       first, imode;

    imode = interactive_mode();
    if (imode) {
        logfn = log_stdout;
    } else {
        logfn = log_write;
    }

    if (mode > HELP_MODE_BRIEF && !shortmode) {
        /* CLI Parameters */
        do_show_cli(server_cb);
    }

    /* System Script Variables */
    if (!shortmode) {
        do_show_system(server_cb, mode);
    }

    /* Global Script Variables */
    if (!shortmode || isglobal) {
        que = runstack_get_que(server_cb->runstack_context, ISGLOBAL);
        first = TRUE;
        for (var = (ncx_var_t *)dlq_firstEntry(que);
             var != NULL;
             var = (ncx_var_t *)dlq_nextEntry(var)) {

            if (var->vartype != VAR_TYP_GLOBAL) {
                continue;
            }

            if (first) {
                (*logfn)("\nGlobal variables\n");
                first = FALSE;
            }
            show_user_var(server_cb, var->name,  var->vartype,
                          var->val, mode);
        }
        if (first) {
            (*logfn)("\nNo global variables\n");
        }
        (*logfn)("\n");
    }

    /* Local Script Variables */
    if (!shortmode || !isglobal || isany) {
        que = runstack_get_que(server_cb->runstack_context, ISLOCAL);
        first = TRUE;
        for (var = (ncx_var_t *)dlq_firstEntry(que);
             var != NULL;
             var = (ncx_var_t *)dlq_nextEntry(var)) {
            if (first) {
                (*logfn)("\nLocal variables\n");
                first = FALSE;
            }
            show_user_var(server_cb, var->name, var->vartype,
                          var->val, mode);
        }
        if (first) {
            (*logfn)("\nNo local variables\n");
        }
        (*logfn)("\n");
    }

    return NO_ERR;

} /* do_show_vars */


/********************************************************************
 * FUNCTION do_show_var (sub-mode of local RPC)
 * 
 * show full info for one user var
 *
 * INPUTS:
 *   server_cb == server control block to use
 *   name == variable name to find 
 *   isglobal == TRUE if global var, FALSE if local var
 *   isany == TRUE if don't care (global or local)
 *         == FALSE to force local or global with 'isglobal'
 *   mode == help mode requested
 *
 * RETURNS:
 *   status
 *********************************************************************/
static status_t
    do_show_var (server_cb_t *server_cb,
                 const xmlChar *name,
                 var_type_t vartype,
                 boolean isany,
                 help_mode_t mode)
{
    val_value_t       *val;
    logfn_t            logfn;
    boolean            imode;

    imode = interactive_mode();
    if (imode) {
        logfn = log_stdout;
    } else {
        logfn = log_write;
    }

    if (isany) {
        /* skipping VAR_TYP_SESSION for now */
        val = var_get_local(server_cb->runstack_context,
                            name);
        if (val) {
            vartype = VAR_TYP_LOCAL;
        } else {
            val = var_get(server_cb->runstack_context,
                          name, VAR_TYP_GLOBAL);
            if (val) {
                vartype = VAR_TYP_GLOBAL;
            } else {
                val = var_get(server_cb->runstack_context,
                              name, VAR_TYP_CONFIG);
                if (val) {
                    vartype = VAR_TYP_CONFIG;
                } else {
                    val = var_get(server_cb->runstack_context,
                                  name, VAR_TYP_SYSTEM);
                    if (val) {
                        vartype = VAR_TYP_SYSTEM;
                    }
                }
            }
        }
    } else {
        val = var_get(server_cb->runstack_context, name, vartype);
    }

    if (val) {
        show_user_var(server_cb, name, vartype, val, mode);
        (*logfn)("\n");
    } else {
        (*logfn)("\nVariable '%s' not found", name);
        return ERR_NCX_DEF_NOT_FOUND;
    }

    return NO_ERR;

} /* do_show_var */


/********************************************************************
 * FUNCTION do_show_module (sub-mode of local RPC)
 * 
 * show module=mod-name
 *
 * INPUTS:
 *    mod == module to show
 *    mode == requested help mode
 * 
 * RETURNS:
 *   status
 *********************************************************************/
static status_t
    do_show_module (const ncx_module_t *mod,
                    help_mode_t mode)
{
    help_data_module(mod, mode);
    return NO_ERR;

} /* do_show_module */


/********************************************************************
 * FUNCTION do_show_one_module (sub-mode of show modules RPC)
 * 
 * for 1 of N: show modules
 *
 * INPUTS:
 *    mod == module to show
 *    mode == requested help mode
 *
 * RETURNS:
 *   status
 *********************************************************************/
static status_t
    do_show_one_module (ncx_module_t *mod,
                        help_mode_t mode)
{
    boolean        imode;

    imode = interactive_mode();

    if (mode == HELP_MODE_BRIEF) {
        if (imode) {
            log_stdout("\n  %s", mod->name); 
        } else {
            log_write("\n  %s", mod->name); 
        }
    } else if (mode == HELP_MODE_NORMAL) {
        if (imode) {
            if (mod->version) {
                log_stdout("\n  %s:%s@%s", 
                           ncx_get_mod_xmlprefix(mod), 
                           mod->name, 
                           mod->version);
            } else {
                log_stdout("\n  %s:%s", 
                           ncx_get_mod_xmlprefix(mod), 
                           mod->name);
            }
        } else {
            if (mod->version) {
                log_write("\n  %s@%s", mod->name, mod->version);
            } else {
                log_write("\n  %s", mod->name);
            }
        }
    } else {
        help_data_module(mod, HELP_MODE_BRIEF);
    }

    return NO_ERR;

}  /* do_show_one_module */


/********************************************************************
 * FUNCTION do_show_modules (sub-mode of local RPC)
 * 
 * show modules
 *
 * INPUTS:
 *    server_cb == server control block to use
 *    mode == requested help mode
 *
 * RETURNS:
 *   status
 *********************************************************************/
static status_t
    do_show_modules (server_cb_t *server_cb,
                     help_mode_t mode)
{
    ncx_module_t  *mod;
    modptr_t      *modptr;
    boolean        anyout, imode;
    status_t       res;

    imode = interactive_mode();
    anyout = FALSE;
    res = NO_ERR;

    if (use_servercb(server_cb)) {
        for (modptr = (modptr_t *)dlq_firstEntry(&server_cb->modptrQ);
             modptr != NULL && res == NO_ERR;
             modptr = (modptr_t *)dlq_nextEntry(modptr)) {

            res = do_show_one_module(modptr->mod, mode);
            anyout = TRUE;
        }
    } else {
        mod = ncx_get_first_module();
        while (mod && res == NO_ERR) {
            res = do_show_one_module(mod, mode);
            anyout = TRUE;
            mod = ncx_get_next_module(mod);
        }
    }

    if (anyout) {
        if (imode) {
            log_stdout("\n");
        } else {
            log_write("\n");
        }
    } else {
        if (imode) {
            log_stdout("\nyangcli: no modules loaded\n");
        } else {
            log_error("\nyangcli: no modules loaded\n");
        }
    }

    return res;

} /* do_show_modules */


/********************************************************************
 * FUNCTION show_one_deviate
 *
 * Print one deviate-stmt according to help mode
 *********************************************************************/
static void
    show_one_deviate (obj_deviate_t *devi,
                      help_mode_t mode,
                      logfn_t logfn)
{
    const xmlChar *argstr;
    const xmlChar *typename;

    if (devi == NULL) {
        return;
    }

    argstr = obj_get_deviate_arg(devi->arg);
    (*logfn)("\n    deviate %s", argstr ? argstr : (const xmlChar *)"--");

    if (mode != HELP_MODE_FULL) {
        return;
    }

    if (devi->type_tkerr.mod) {
        if (devi->typdef) {
            typename = typ_get_name(devi->typdef);
            (*logfn)("\n      type %s",
                     typename ? typename : (const xmlChar *)"?");
        } else {
            (*logfn)("\n      type (applied)");
        }
    }
    if (devi->units_tkerr.mod) {
        if (devi->units) {
            (*logfn)("\n      units %s", devi->units);
        } else {
            (*logfn)("\n      units (applied)");
        }
    }
    if (devi->default_tkerr.mod) {
        if (devi->defval) {
            (*logfn)("\n      default %s", devi->defval);
        } else {
            (*logfn)("\n      default (applied)");
        }
    }
    if (devi->config_tkerr.mod) {
        (*logfn)("\n      config %s",
                 devi->config ? (const xmlChar *)"true"
                              : (const xmlChar *)"false");
    }
    if (devi->mandatory_tkerr.mod) {
        (*logfn)("\n      mandatory %s",
                 devi->mandatory ? (const xmlChar *)"true"
                                 : (const xmlChar *)"false");
    }
    if (devi->minelems_tkerr.mod) {
        (*logfn)("\n      min-elements %u", devi->minelems);
    }
    if (devi->maxelems_tkerr.mod) {
        (*logfn)("\n      max-elements %u", devi->maxelems);
    }

} /* show_one_deviate */


/********************************************************************
 * FUNCTION show_one_deviation_stmt
 *
 * Print one deviation-stmt and its deviate children
 *********************************************************************/
static void
    show_one_deviation_stmt (obj_deviation_t *deviation,
                             help_mode_t mode,
                             logfn_t logfn)
{
    obj_deviate_t *devi;
    const xmlChar *target;

    if (deviation == NULL) {
        return;
    }

    target = deviation->target;
    if (target == NULL && deviation->targobj) {
        target = obj_get_name(deviation->targobj);
    }

    (*logfn)("\n  deviation %s",
             target ? target : (const xmlChar *)"?");

    if (mode == HELP_MODE_BRIEF) {
        return;
    }

    for (devi = (obj_deviate_t *)dlq_firstEntry(&deviation->deviateQ);
         devi != NULL;
         devi = (obj_deviate_t *)dlq_nextEntry(devi)) {
        show_one_deviate(devi, mode, logfn);
    }

} /* show_one_deviation_stmt */


/********************************************************************
 * FUNCTION deviation_belongs_to_savedev
 *
 * TRUE if this deviation statement came from savedev->devmodule
 *********************************************************************/
static boolean
    deviation_belongs_to_savedev (const obj_deviation_t *deviation,
                                  const ncx_save_deviations_t *savedev)
{
    if (deviation == NULL || savedev == NULL ||
        deviation->devmodname == NULL || savedev->devmodule == NULL) {
        return FALSE;
    }
    return (xml_strcmp(deviation->devmodname, savedev->devmodule) == 0);
}

/********************************************************************
 * FUNCTION deviation_matches_filter
 *
 * TRUE if this savedev entry should be shown for filter_modname
 *********************************************************************/
static boolean
    deviation_matches_filter (server_cb_t *server_cb,
                              ncx_save_deviations_t *savedev,
                              const xmlChar *filter_modname)
{
    ncx_module_t *mod;
    modptr_t *modptr;
    ncx_save_deviations_t *devmod;
    obj_deviation_t *deviation;

    if (filter_modname == NULL) {
        return TRUE;
    }

    /* Match the deviation module name itself */
    if (savedev->devmodule &&
        !xml_strcmp(savedev->devmodule, filter_modname)) {
        return TRUE;
    }

    if (!use_servercb(server_cb)) {
        return FALSE;
    }

    for (modptr = (modptr_t *)dlq_firstEntry(&server_cb->modptrQ);
         modptr != NULL;
         modptr = (modptr_t *)dlq_nextEntry(modptr)) {

        mod = modptr->mod;
        if (mod == NULL) {
            continue;
        }

        /* Match target module via its list of applied deviation modules */
        if (mod->name && !xml_strcmp(mod->name, filter_modname)) {
            for (devmod = (ncx_save_deviations_t *)
                     dlq_firstEntry(&mod->devmodlist);
                 devmod != NULL;
                 devmod = (ncx_save_deviations_t *)dlq_nextEntry(devmod)) {
                if (devmod->devmodule &&
                    savedev->devmodule &&
                    !xml_strcmp(devmod->devmodule, savedev->devmodule)) {
                    return TRUE;
                }
            }
        }

        /* Match target module via retained deviation statements */
        for (deviation = (obj_deviation_t *)
                 dlq_firstEntry(&mod->deviationQ);
             deviation != NULL;
             deviation = (obj_deviation_t *)dlq_nextEntry(deviation)) {

            if (!deviation_belongs_to_savedev(deviation, savedev)) {
                continue;
            }

            if (deviation->targmodname &&
                !xml_strcmp(deviation->targmodname, filter_modname)) {
                return TRUE;
            }
        }
    }

    return FALSE;

} /* deviation_matches_filter */


/********************************************************************
 * FUNCTION do_show_one_deviation_module
 *
 * show deviations: one deviation module from autoload_savedevQ
 *
 * When filter_modname is a target module (not the deviation module),
 * only print statements whose targmodname matches the filter.
 *********************************************************************/
static status_t
    do_show_one_deviation_module (server_cb_t *server_cb,
                                  ncx_save_deviations_t *savedev,
                                  help_mode_t mode,
                                  const xmlChar *filter_modname,
                                  boolean *anyout)
{
    ncx_module_t *mod;
    modptr_t *modptr;
    obj_deviation_t *deviation;
    logfn_t logfn;
    boolean imode;
    boolean printed_header;
    boolean any_stmt;
    boolean filter_is_devmodule;

    imode = interactive_mode();
    logfn = imode ? log_stdout : log_write;
    printed_header = FALSE;
    any_stmt = FALSE;
    filter_is_devmodule =
        (filter_modname != NULL &&
         savedev->devmodule != NULL &&
         !xml_strcmp(filter_modname, savedev->devmodule));

    if (mode == HELP_MODE_BRIEF) {
        if (savedev->devrevision) {
            (*logfn)("\n  %s@%s", savedev->devmodule, savedev->devrevision);
        } else {
            (*logfn)("\n  %s", savedev->devmodule);
        }
        *anyout = TRUE;
        return NO_ERR;
    }

    if (!use_servercb(server_cb)) {
        if (savedev->devrevision) {
            (*logfn)("\nDeviation module: %s@%s",
                     savedev->devmodule, savedev->devrevision);
        } else {
            (*logfn)("\nDeviation module: %s", savedev->devmodule);
        }
        *anyout = TRUE;
        return NO_ERR;
    }

    for (modptr = (modptr_t *)dlq_firstEntry(&server_cb->modptrQ);
         modptr != NULL;
         modptr = (modptr_t *)dlq_nextEntry(modptr)) {

        mod = modptr->mod;
        if (mod == NULL) {
            continue;
        }

        for (deviation = (obj_deviation_t *)
                 dlq_firstEntry(&mod->deviationQ);
             deviation != NULL;
             deviation = (obj_deviation_t *)dlq_nextEntry(deviation)) {

            if (!deviation_belongs_to_savedev(deviation, savedev)) {
                continue;
            }

            /* When filtering by target module, only show matching stmts */
            if (filter_modname && !filter_is_devmodule) {
                if (deviation->targmodname == NULL ||
                    xml_strcmp(deviation->targmodname, filter_modname)) {
                    continue;
                }
            }

            if (!printed_header) {
                if (savedev->devrevision) {
                    (*logfn)("\nDeviation module: %s@%s",
                             savedev->devmodule, savedev->devrevision);
                } else {
                    (*logfn)("\nDeviation module: %s", savedev->devmodule);
                }
                printed_header = TRUE;
                *anyout = TRUE;
            }

            show_one_deviation_stmt(deviation, mode, logfn);
            any_stmt = TRUE;
        }
    }

    if (printed_header && !any_stmt && mode != HELP_MODE_BRIEF) {
        (*logfn)("\n  (no deviation statements retained)");
    }

    return NO_ERR;

} /* do_show_one_deviation_module */


/********************************************************************
 * FUNCTION do_show_deviations
 *
 * show deviations [brief|full]
 * show deviation=<module-name>
 *
 * INPUTS:
 *    server_cb == server control block to use
 *    mode == requested help mode
 *    filter_modname == optional module name filter (NULL = all)
 *
 * RETURNS:
 *   status
 *********************************************************************/
static status_t
    do_show_deviations (server_cb_t *server_cb,
                        help_mode_t mode,
                        const xmlChar *filter_modname)
{
    ncx_save_deviations_t *savedev;
    ses_cb_t *scb;
    mgr_scb_t *mscb;
    logfn_t logfn;
    boolean imode, anyout;
    status_t res;

    imode = interactive_mode();
    logfn = imode ? log_stdout : log_write;
    anyout = FALSE;
    res = NO_ERR;

    scb = mgr_ses_get_scb(server_cb->mysid);
    if (scb == NULL) {
        (*logfn)("\nError: No session available."
                 " Not connected to any server.\n");
        return ERR_NCX_OPERATION_FAILED;
    }

    mscb = (mgr_scb_t *)scb->mgrcb;
    if (mscb) {
        /* Walk session modules for retained deviationQ entries.
         * Always restore the default modQ afterward so subsequent
         * CLI parsing still finds yangcli local commands.
         */
        ncx_set_cur_modQ(&mscb->temp_modQ);
    }

    for (savedev = (ncx_save_deviations_t *)
             dlq_firstEntry(&server_cb->autoload_savedevQ);
         savedev != NULL && res == NO_ERR;
         savedev = (ncx_save_deviations_t *)dlq_nextEntry(savedev)) {

        if (!deviation_matches_filter(server_cb, savedev, filter_modname)) {
            continue;
        }

        res = do_show_one_deviation_module(server_cb, savedev, mode,
                                           filter_modname, &anyout);
    }

    if (mscb) {
        ncx_reset_modQ();
    }

    if (anyout) {
        (*logfn)("\n");
    } else if (filter_modname) {
        (*logfn)("\nyangcli: no deviations found for module '%s'\n",
                 filter_modname);
    } else {
        (*logfn)("\nyangcli: no deviation modules loaded\n");
    }

    return res;

} /* do_show_deviations */


/********************************************************************
 * FUNCTION do_show_one_object (sub-mode of show objects local RPC)
 * 
 * show objects: 1 of N
 *
 * INPUTS:
 *    obj == object to show
 *    mode == requested help mode
 *    anyout == address of return anyout status
 *
 * OUTPUTS:
 *    *anyout set to TRUE only if any suitable objects found
 *
 * RETURNS:
 *   status
 *********************************************************************/
static status_t
    do_show_one_object (obj_template_t *obj,
                        help_mode_t mode,
                        boolean *anyout)
{
    boolean               imode;

    imode = interactive_mode();

    if (obj_is_data_db(obj) && 
        obj_has_name(obj) &&
        !obj_is_hidden(obj) && !obj_is_abstract(obj)) {

        if (mode == HELP_MODE_BRIEF) {
            if (imode) {
                log_stdout("\n%s:%s",
                           obj_get_mod_name(obj),
                           obj_get_name(obj));
            } else {
                log_write("\n%s:%s",
                          obj_get_mod_name(obj),
                          obj_get_name(obj));
            }
        } else {
            obj_dump_template(obj, mode-1, 0, 0); 
        }
        *anyout = TRUE;
    }

    return NO_ERR;

} /* do_show_one_object */


/********************************************************************
 * FUNCTION do_show_objects (sub-mode of local RPC)
 * 
 * show objects
 *
 * INPUTS:
 *    server_cb == server control block to use
 *    mode == requested help mode
 *
 * RETURNS:
 *    status
 *********************************************************************/
static status_t
    do_show_objects (server_cb_t *server_cb,
                     help_mode_t mode)
{
    ncx_module_t         *mod;
    obj_template_t       *obj;
    modptr_t             *modptr;
    boolean               anyout, imode;
    status_t              res;

    imode = interactive_mode();
    anyout = FALSE;
    res = NO_ERR;

    if (use_servercb(server_cb)) {
        for (modptr = (modptr_t *)
                 dlq_firstEntry(&server_cb->modptrQ);
             modptr != NULL;
             modptr = (modptr_t *)dlq_nextEntry(modptr)) {

            for (obj = ncx_get_first_object(modptr->mod);
                 obj != NULL && res == NO_ERR;
                 obj = ncx_get_next_object(modptr->mod, obj)) {

                res = do_show_one_object(obj, mode, &anyout);
            }
        }
    } else {
        mod = ncx_get_first_module();
        while (mod) {
            for (obj = ncx_get_first_object(mod);
                 obj != NULL && res == NO_ERR;
                 obj = ncx_get_next_object(mod, obj)) {

                res = do_show_one_object(obj, mode, &anyout);
            }
            mod = (ncx_module_t *)ncx_get_next_module(mod);
        }
    }
    if (anyout) {
        if (imode) {
            log_stdout("\n");
        } else {
            log_write("\n");
        }
    }

    return res;

} /* do_show_objects */


/********************************************************************
 * FUNCTION do_show (local RPC)
 * 
 * show module=mod-name
 *      modules
 *      def=def-nmae
 *
 * Get the specified parameter and show the internal info,
 * based on the parameter
 *
 * INPUTS:
 * server_cb == server control block to use
 *    rpc == RPC method for the show command
 *    line == CLI input in progress
 *    len == offset into line buffer to start parsing
 *
 * RETURNS:
 *   status
 *********************************************************************/
status_t
    do_show (server_cb_t *server_cb,
             obj_template_t *rpc,
             const xmlChar *line,
             uint32  len)
{
    val_value_t        *valset, *parm;
    ncx_module_t       *mod;
    status_t            res;
    boolean             imode, done;
    help_mode_t         mode;
    xmlChar             versionbuffer[NCX_VERSION_BUFFSIZE];

    res = NO_ERR;
    imode = interactive_mode();
    valset = get_valset(server_cb, rpc, &line[len], &res);

    if (valset && res == NO_ERR) {
        mode = HELP_MODE_NORMAL;

        /* check if the 'brief' flag is set first */
        parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_BRIEF);
        if (parm && parm->res == NO_ERR) {
            mode = HELP_MODE_BRIEF;
        } else {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_FULL);
            if (parm && parm->res == NO_ERR) {
                mode = HELP_MODE_FULL;
            }
        }
            
        /* get the 1 of N 'showtype' choice */
        done = FALSE;

        /* show cli */
        parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_CLI);
        if (parm) {
            do_show_cli(server_cb);
            done = TRUE;
        }

        /* show local <foo> */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_LOCAL);
            if (parm) {
                res = do_show_var(server_cb, VAL_STR(parm),  VAR_TYP_LOCAL, 
                                  FALSE, mode);
                done = TRUE;
            }
        }

        /* show locals */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_LOCALS);
            if (parm) {
                res = do_show_vars(server_cb, mode, TRUE, FALSE, FALSE);
                done = TRUE;
            }
        }

        /* show objects */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_OBJECTS);
            if (parm) {
                res = do_show_objects(server_cb, mode);
                done = TRUE;
            }
        }

        /* show global */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_GLOBAL);
            if (parm) {
                res = do_show_var(server_cb, VAL_STR(parm), VAR_TYP_GLOBAL, 
                                  FALSE, mode);
                done = TRUE;
            }
        }

        /* show globals */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_GLOBALS);
            if (parm) {
                res = do_show_vars(server_cb, mode, TRUE, TRUE, FALSE);
                done = TRUE;
            }
        }

        /* show session */
        parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_SESSION);
        if (parm) {
            do_show_session(server_cb, mode);
            done = TRUE;
        }

        /* show system */
        parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_SYSTEM);
        if (parm) {
            do_show_system(server_cb, mode);
            done = TRUE;
        }

        /* show var <foo> */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_VAR);
            if (parm) {
                res = do_show_var(server_cb, VAL_STR(parm), VAR_TYP_NONE, 
                                  TRUE, mode);
                done = TRUE;
            }
        }

        /* show vars */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_VARS);
            if (parm) {
                res = do_show_vars(server_cb, mode, FALSE, FALSE, TRUE);
                done = TRUE;
            }
        }

        /* show module <foo> */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_MODULE);
            if (parm) {
                mod = find_module(server_cb, VAL_STR(parm));
                if (mod) {
                    res = do_show_module(mod, mode);
                } else {
                    if (imode) {
                        log_stdout("\nyangcli: module (%s) not loaded",
                                   VAL_STR(parm));
                    } else {
                        log_error("\nyangcli: module (%s) not loaded",
                                  VAL_STR(parm));
                    }
                }
                done = TRUE;
            }
        }

        /* show modules */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_MODULES);
            if (parm) {
                res = do_show_modules(server_cb, mode);
                done = TRUE;
            }
        }

        /* show deviations */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_DEVIATIONS);
            if (parm) {
                res = do_show_deviations(server_cb, mode, NULL);
                done = TRUE;
            }
        }

        /* show deviation=<module> */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, YANGCLI_DEVIATION);
            if (parm) {
                res = do_show_deviations(server_cb, mode, VAL_STR(parm));
                done = TRUE;
            }
        }

        /* show version */
        if (!done) {
            parm = val_find_child(valset, YANGCLI_MOD, NCX_EL_VERSION);
            if (parm) {
                res = ncx_get_version(versionbuffer, NCX_VERSION_BUFFSIZE);
                if (res == NO_ERR) {
                    if (imode) {
                        log_stdout("\nyangcli version %s\n", versionbuffer);
                    } else {
                        log_write("\nyangcli version %s\n", versionbuffer);
                    }
                }
                done = TRUE;
            }
        }
    }

    if (valset) {
        val_free_value(valset);
    }

    return res;

}  /* do_show */


/* END yangcli_show.c */
