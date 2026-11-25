/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   ConfigValidator.hpp                                :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: csturny <csturny@student.42lausanne.ch>    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/05/03 10:28:21 by csturny           #+#    #+#             */
/*   Updated: 2026/05/03 10:28:26 by csturny          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CONFIGVALIDATOR_HPP
#define CONFIGVALIDATOR_HPP

#include "Parsing.hpp"
#include <vector>
#include <set>
#include <stdexcept>
#include <sstream> 

void validateConfig(const std::vector<ServerConfig>& servers);

#endif